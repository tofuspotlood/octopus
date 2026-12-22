/* =========================================================================
 * src/octopssp/include/eval.h - Layer 5: HALFKA NNUE EVALUATION PIPELINE
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSSP_EVAL_H
#define OCTOPSSP_EVAL_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdalign.h>

#if __has_include("types.h")
#include "types.h"
#elif __has_include("octopssp/include/types.h")
#include "octopssp/include/types.h"
#else
#include "../types.h"
#endif

#if __has_include("state_info.h")
#include "state_info.h"
#elif __has_include("octopssp/include/state_info.h")
#include "octopssp/include/state_info.h"
#else
#include "../state_info.h"
#endif

#if __has_include("chess.h")
#include "chess.h"
#elif __has_include("octopssp/include/chess.h")
#include "octopssp/include/chess.h"
#else
#include "../chess.h"
#endif

/* HalfKA NNUE Dimension Constants */
#define EVAL_ACCUMULATOR_SIZE 256
#define EVAL_L1_SIZE 32
#define EVAL_K_BUCKETS 8
#define EVAL_FEATURE_SIZE (768 * EVAL_K_BUCKETS)

/* 64-Byte Aligned Dual-Perspective Accumulator Structure */
typedef struct {
    alignas(64) int16_t accumulation[2][EVAL_ACCUMULATOR_SIZE];
    bool computed[2];
} eval_accumulator_t;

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

/* Computes Stage 4 leaf node NNUE evaluation score (quantized via score & ~0x03) */
int16_t octopssp_eval_position(const board_t* brd, state_info_t* st);

/* Performs full accumulator refresh from scratch for the given player perspective */
void octopssp_eval_refresh_accumulator(const board_t* brd, eval_accumulator_t* acc, color_t perspective);

/* Incrementally updates accumulator based on StateInfo dirty_log entries */
bool octopssp_eval_update_accumulator(const state_info_t* st, eval_accumulator_t* acc, color_t perspective);

/* Compares incremental accumulator update parity against fresh recomputation */
bool octopssp_eval_verify_accumulator(const board_t* brd, const state_info_t* st);

/* Executes standalone Layer 5 HalfKA NNUE self-diagnostic test suite */
bool octopssp_eval_run_diagnostics(void);

/* Processes position/training dataset file and runs evaluation diagnostics */
bool octopssp_eval_load_dataset(const char* dataset_path, uint64_t max_positions, eval_diag_stats_t* out_stats);

#endif /* OCTOPSSP_EVAL_H */
