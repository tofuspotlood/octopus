/* =========================================================================
 * src/octopssp/include/nnue.h - Layer 5a: HALFKAv2_HM NNUE SUBSTRATE
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSP_NNUE_H
#define OCTOPSP_NNUE_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdalign.h>

#include "types.h"
#include "state_info.h"
#include "chess.h"
#include "macro_utils.h"

/* HalfKAv2_hm NNUE Dimension Constants */
#define NNUE_ACCUMULATOR_SIZE 256
#define NNUE_L1_SIZE 32
#define NNUE_K_BUCKETS 32
#define NNUE_FEATURE_SIZE (768 * NNUE_K_BUCKETS)

/* Precomputed 32-Bucket Spatial Factorizer Lookup Table */
extern uint16_t halfkav2_factorizer_table[64][14][64];

/* HalfKAv2_hm Factorizer Index Lookup Macro */
#define HALFKA_V2_ORIENTED_INDEX(sq, piece, king_sq) \
    (halfkav2_factorizer_table[(king_sq)][(piece)][(sq)])

/* 64-Byte Aligned Dual-Perspective Accumulator Structure */
typedef struct {
    alignas(64) int16_t accumulation[2][NNUE_ACCUMULATOR_SIZE];
    bool computed[2];
} nnue_accumulator_t;

typedef nnue_accumulator_t eval_accumulator_t;

/* 64-Byte Aligned HalfKAv2_hm Quantized Network Weights Structure (12.60 MB Layout) */
typedef struct {
    /* 24,576 Features x 256 Accumulator Channels = 6,291,456 int16_t (12.58 MB) */
    alignas(64) int16_t ft_weights[NNUE_FEATURE_SIZE * NNUE_ACCUMULATOR_SIZE];
    alignas(64) int16_t ft_biases[NNUE_ACCUMULATOR_SIZE];

    alignas(64) int8_t  l1_weights[512 * NNUE_L1_SIZE];
    alignas(64) int32_t l1_biases[NNUE_L1_SIZE];

    alignas(64) int8_t  l2_weights[NNUE_L1_SIZE];
    int32_t             l2_bias;
} HalfKAv2_NNUEWeights;

/* Global NNUE Network Weights Instance & Initialization Flag */
extern alignas(64) HalfKAv2_NNUEWeights g_nnue_weights;
extern bool g_nnue_initialized;
#define g_eval_initialized g_nnue_initialized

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
    double elapsed_sec;
} nnue_diag_stats_t;

typedef nnue_diag_stats_t eval_diag_stats_t;

/* Helper: Clipped Squared ReLU Activation Function: clamp(x, 0, 127)^2 */
static inline int32_t sqr_clipped_relu(int16_t val) {
    if (val <= 0) return 0;
    if (val >= 127) return 127 * 127;
    return (int32_t)val * (int32_t)val;
}

/* Helper: Signed 32-bit to 16-bit Saturation Guard */
static inline int16_t saturate_to_int16(int32_t val) {
    if (val > 32767) return 32767;
    if (val < -32768) return -32768;
    return (int16_t)val;
}

/* Helper: Extract piece type (1..6 for friendly, 7..12 for enemy relative to perspective) and oriented square */
uint8_t get_oriented_piece_and_sq(const board_t* brd, square_t sq, color_t perspective, square_t* out_sq);

/* Layer 5a NNUE Engine Initialization Protocol */
bool octopssp_nnue_init(const char* weights_file);

/* Performs full accumulator refresh from scratch for the given player perspective */
void octopssp_nnue_refresh_accumulator(const board_t* brd, nnue_accumulator_t* acc, color_t perspective);

/* Incrementally updates accumulator based on StateInfo dirty_log entries */
bool octopssp_nnue_update_accumulator(const state_info_t* st, nnue_accumulator_t* acc, color_t perspective);

/* Compares incremental accumulator update parity against fresh recomputation */
bool octopssp_nnue_verify_accumulator(const board_t* brd, const state_info_t* st);

/* Processes FEN text dataset file and populates evaluation diagnostics */
bool octopssp_nnue_load_dataset_fen(const char* dataset_path, uint64_t max_positions, nnue_diag_stats_t* out_stats);

/* Processes binary binpack dataset file and populates evaluation diagnostics */
bool octopssp_nnue_load_binpack(const char* binpack_path, uint64_t max_positions, nnue_diag_stats_t* out_stats);

#endif /* OCTOPSP_NNUE_H */
