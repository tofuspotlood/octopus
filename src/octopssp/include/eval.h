/* =========================================================================
 * src/octopssp/include/eval.h - Layer 5: HALFKAv2_HM NNUE EVALUATION PIPELINE
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSP_EVAL_H
#define OCTOPSP_EVAL_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdalign.h>

#include "types.h"
#include "state_info.h"
#include "chess.h"
#include "macro_utils.h"

/* HalfKAv2_hm NNUE Dimension Constants */
#define EVAL_ACCUMULATOR_SIZE 256
#define EVAL_L1_SIZE 32
#define K_BUCKETS_V2 32
#define EVAL_K_BUCKETS K_BUCKETS_V2
#define EVAL_FEATURE_SIZE (768 * K_BUCKETS_V2)

/* Precomputed 32-Bucket Spatial Factorizer Lookup Table */
extern const uint16_t halfkav2_factorizer_table[64][14][64];

/* HalfKAv2_hm Factorizer Index Lookup Macro */
#define HALFKA_V2_ORIENTED_INDEX(sq, piece, king_sq) \
    (halfkav2_factorizer_table[(king_sq)][(piece)][(sq)])

/* 64-Byte Aligned Dual-Perspective Accumulator Structure */
typedef struct {
    alignas(64) int16_t accumulation[2][EVAL_ACCUMULATOR_SIZE];
    bool computed[2];
} eval_accumulator_t;

/* 64-Byte Aligned HalfKAv2_hm Quantized Network Weights Structure */
typedef struct {
    alignas(64) int16_t ft_weights[K_BUCKETS_V2 * EVAL_FEATURE_SIZE];
    alignas(64) int16_t ft_biases[EVAL_ACCUMULATOR_SIZE];

    alignas(64) int8_t  l1_weights[512 * EVAL_L1_SIZE];
    alignas(64) int32_t l1_biases[EVAL_L1_SIZE];

    alignas(64) int8_t  l2_weights[EVAL_L1_SIZE];
    int32_t             l2_bias;
} HalfKAv2_NNUEWeights;

/* Diagnostic & Performance Verification Metrics Structure */
typedef struct {
    uint64_t positions_evaluated;
    uint64_t accumulator_refreshes;
    uint64_t accumulator_updates;
    uint64_t parity_verifications_passed;
    uint64_t parity_verifications_failed;
    int16_t min_score;
    int16_t max_score;
    double total_score_sum;
} eval_diag_stats_t;

/* Initializes Layer 5 NNUE evaluation pipeline parameters */
void octopssp_eval_init(const char* weights_file);

/* Perspective-split compile-time leaf node NNUE evaluation routines */
int16_t octopssp_eval_position_white(const board_t* brd, state_info_t* st);
int16_t octopssp_eval_position_black(const board_t* brd, state_info_t* st);

/* Side-to-move dynamic evaluation dispatcher wrapper */
int16_t octopssp_eval_position_side(const board_t* brd, state_info_t* st, color_t side_to_move);

/* Default evaluation routine (White perspective / backward compatibility) */
int16_t octopssp_eval_position(const board_t* brd, state_info_t* st);

/* Performs full accumulator refresh from scratch for the given player perspective */
void octopssp_eval_refresh_accumulator(const board_t* brd, eval_accumulator_t* acc, color_t perspective);

/* Incrementally updates accumulator based on StateInfo dirty_log entries */
bool octopssp_eval_update_accumulator(const state_info_t* st, eval_accumulator_t* acc, color_t perspective);

/* Compares incremental accumulator update parity against fresh recomputation */
bool octopssp_eval_verify_accumulator(const board_t* brd, const state_info_t* st);

/* Processes position/training dataset file and runs evaluation diagnostics */
bool octopssp_eval_load_dataset(const char* dataset_path, uint64_t max_positions, eval_diag_stats_t* out_stats);

#endif /* OCTOPSP_EVAL_H */
