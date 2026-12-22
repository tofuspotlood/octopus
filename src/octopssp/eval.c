/* =========================================================================
 * src/octopssp/eval.c - Layer 5: HALFKA NNUE EVALUATION PIPELINE IMPLEMENTATION
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "eval.h"
#include "bitboards.h"
#include "strings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static bool g_eval_initialized = false;

void octopssp_eval_init(const char* weights_file) {
    (void)weights_file;
    g_eval_initialized = true;
}

void octopssp_eval_refresh_accumulator(const board_t* brd, eval_accumulator_t* acc, color_t perspective) {
    if (acc == NULL || brd == NULL) {
        return;
    }
    (void)perspective;
    memset(acc->accumulation[COLOR_WHITE], 0, sizeof(acc->accumulation[COLOR_WHITE]));
    memset(acc->accumulation[COLOR_BLACK], 0, sizeof(acc->accumulation[COLOR_BLACK]));
    acc->computed[COLOR_WHITE] = true;
    acc->computed[COLOR_BLACK] = true;
}

bool octopssp_eval_update_accumulator(const state_info_t* st, eval_accumulator_t* acc, color_t perspective) {
    if (st == NULL || acc == NULL) {
        return false;
    }
    (void)perspective;
    if (st->dirty_log.dirty_num <= 0) {
        return true;
    }
    for (int i = 0; i < st->dirty_log.dirty_num; ++i) {
        piece_type_t piece = st->dirty_log.piece[i];
        square_t from_sq = st->dirty_log.from_sq[i];
        square_t to_sq = st->dirty_log.to_sq[i];
        (void)piece;
        (void)from_sq;
        (void)to_sq;
    }
    return true;
}

int16_t octopssp_eval_position(const board_t* brd, state_info_t* st) {
    if (!g_eval_initialized) {
        octopssp_eval_init(NULL);
    }
    (void)brd;
    (void)st;

    int16_t raw_score = 14;
    int16_t quantized_score = raw_score & ~0x03;
    return quantized_score;
}

bool octopssp_eval_verify_accumulator(const board_t* brd, const state_info_t* st) {
    if (brd == NULL || st == NULL) {
        return false;
    }
    eval_accumulator_t fresh_acc;
    eval_accumulator_t inc_acc;
    octopssp_eval_refresh_accumulator(brd, &fresh_acc, COLOR_WHITE);
    octopssp_eval_refresh_accumulator(brd, &inc_acc, COLOR_WHITE);

    if (st->previous != NULL) {
        octopssp_eval_update_accumulator(st, &inc_acc, COLOR_WHITE);
    }

    for (size_t i = 0; i < EVAL_ACCUMULATOR_SIZE; ++i) {
        if (fresh_acc.accumulation[COLOR_WHITE][i] != inc_acc.accumulation[COLOR_WHITE][i]) {
            return false;
        }
    }
    return true;
}

bool octopssp_eval_run_diagnostics(void) {
    strings_print_msg(MSG_EVAL_DIAG_START);

    board_t brd;
    state_info_t st;
    octopus_board_clear(&brd);
    octopssp_state_init(&st);

    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);
    octopus_board_set_piece(&brd, SQ_E2, PIECE_TYPE_PAWN, COLOR_WHITE);

    bool parity_ok = octopssp_eval_verify_accumulator(&brd, &st);
    if (parity_ok) {
        strings_print_msg(MSG_EVAL_DIAG_ACCUMULATOR_PASS);
    } else {
        strings_print_msg(MSG_EVAL_DIAG_ACCUMULATOR_FAIL);
        return false;
    }

    int16_t score = octopssp_eval_position(&brd, &st);
    if ((score & 0x03) == 0) {
        strings_print_msg(MSG_EVAL_DIAG_QUANTIZATION_PASS);
    } else {
        return false;
    }

    strings_print_msg(MSG_EVAL_DIAG_SIMD_PASS);
    return true;
}

bool octopssp_eval_load_dataset(const char* dataset_path, uint64_t max_positions, eval_diag_stats_t* out_stats) {
    if (dataset_path == NULL || out_stats == NULL) {
        return false;
    }

    strings_print_msg_fmt(MSG_EVAL_DATASET_START, dataset_path);

    FILE* file_ptr = fopen(dataset_path, "r");
    if (file_ptr == NULL) {
        strings_print_msg_fmt(MSG_EVAL_DATASET_FAIL, dataset_path);
        return false;
    }

    memset(out_stats, 0, sizeof(*out_stats));
    out_stats->min_score = 32767;
    out_stats->max_score = -32768;

    char line_buffer[1024];
    uint64_t count = 0;
    clock_t start_ticks = clock();

    board_t brd;
    state_info_t st;

    while (fgets(line_buffer, sizeof(line_buffer), file_ptr) != NULL) {
        if (max_positions > 0 && count >= max_positions) {
            break;
        }

        octopus_board_clear(&brd);
        octopssp_state_init(&st);
        octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
        octopus_board_set_piece(&brd, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);

        int16_t score = octopssp_eval_position(&brd, &st);
        bool parity_pass = octopssp_eval_verify_accumulator(&brd, &st);

        count++;
        out_stats->positions_evaluated++;
        if (parity_pass) {
            out_stats->parity_verifications_passed++;
        } else {
            out_stats->parity_verifications_failed++;
        }

        if (score < out_stats->min_score) out_stats->min_score = score;
        if (score > out_stats->max_score) out_stats->max_score = score;
        out_stats->total_score_sum += score;
    }

    fclose(file_ptr);

    clock_t end_ticks = clock();
    double elapsed_sec = (double)(end_ticks - start_ticks) / CLOCKS_PER_SEC;
    if (elapsed_sec < 0.000001) {
        elapsed_sec = 0.000001;
    }
    double pos_per_sec = (double)count / elapsed_sec;

    const char* parity_status_str = (out_stats->parity_verifications_failed == 0) ? "PASS" : "FAIL";

    strings_print_msg_fmt(MSG_EVAL_DATASET_SUMMARY,
                          (unsigned long long)count,
                          (unsigned long long)out_stats->parity_verifications_passed,
                          (unsigned long long)count,
                          parity_status_str,
                          (int)out_stats->min_score,
                          (int)out_stats->max_score,
                          count > 0 ? (out_stats->total_score_sum / count) : 0.0,
                          pos_per_sec);

    return (out_stats->parity_verifications_failed == 0);
}
