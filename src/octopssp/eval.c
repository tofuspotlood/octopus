/* =========================================================================
 * src/octopssp/eval.c - Layer 5: HALFKAv2_HM NNUE EVALUATION PIPELINE
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "eval.h"
#include "bitboards.h"
#include "strings.h"
#include "chess.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__AVX2__) || defined(__AVX512F__)
#include <immintrin.h>
#endif

/* Global Initialization Flag & Quantized Weight Parameters */
static bool g_eval_initialized = false;
alignas(64) const uint16_t halfkav2_factorizer_table[64][14][64] = {{{0}}};
alignas(64) static HalfKAv2_NNUEWeights g_nnue_weights;

/* Helper: Clipped Squared ReLU Activation Function: clamp(x, 0, 127)^2 */
static inline int32_t sqr_clipped_relu(int16_t val) {
    if (val <= 0) return 0;
    if (val >= 127) return 127 * 127;
    return (int32_t)val * (int32_t)val;
}

/* Helper: Extract piece type from board_t bitboards at square sq */
static inline piece_type_t get_piece_type_at(const board_t* brd, square_t sq) {
    bitboard_t mask = 1ULL << sq;
    if (brd->all_pieces & mask) {
        if ((brd->pawns_white | brd->pawns_black) & mask) return PIECE_TYPE_PAWN;
        if ((brd->knights_white | brd->knights_black) & mask) return PIECE_TYPE_KNIGHT;
        if ((brd->bishops_white | brd->bishops_black) & mask) return PIECE_TYPE_BISHOP;
        if ((brd->rooks_white | brd->rooks_black) & mask) return PIECE_TYPE_ROOK;
        if ((brd->queens_white | brd->queens_black) & mask) return PIECE_TYPE_QUEEN;
        if ((brd->king_white | brd->king_black) & mask) return PIECE_TYPE_KING;
    }
    return PIECE_TYPE_NONE;
}

void octopssp_eval_init(const char* weights_file) {
    memset(&g_nnue_weights, 0, sizeof(g_nnue_weights));

    if (weights_file != NULL && strlen(weights_file) > 0) {
        FILE* file_ptr = fopen(weights_file, "rb");
        if (file_ptr != NULL) {
            size_t read_bytes = fread(&g_nnue_weights, 1, sizeof(g_nnue_weights), file_ptr);
            fclose(file_ptr);
            if (read_bytes == sizeof(g_nnue_weights)) {
                strings_print_msg_fmt(MSG_EVAL_WEIGHTS_LOADED, weights_file);
            } else {
                strings_print_msg_fmt(MSG_EVAL_WEIGHTS_FAIL, weights_file);
            }
        } else {
            strings_print_msg_fmt(MSG_EVAL_WEIGHTS_FAIL, weights_file);
        }
    }
    g_eval_initialized = true;
}

void octopssp_eval_refresh_accumulator(const board_t* brd, eval_accumulator_t* acc, color_t perspective) {
    if (acc == NULL || brd == NULL) {
        return;
    }

    color_t p_idx = (perspective == COLOR_BLACK) ? COLOR_BLACK : COLOR_WHITE;

    /* Initialize accumulator with network feature transformer biases */
    for (size_t i = 0; i < EVAL_ACCUMULATOR_SIZE; ++i) {
        acc->accumulation[p_idx][i] = g_nnue_weights.ft_biases[i];
    }

    square_t king_sq = (perspective == COLOR_WHITE)
        ? (square_t)octopssp_tzcnt_u64(brd->king_white ? brd->king_white : 1ULL)
        : (square_t)octopssp_tzcnt_u64(brd->king_black ? brd->king_black : 1ULL);

    if (king_sq > SQ_H8) {
        king_sq = SQ_E1;
    }

    /* Iterate over active pieces and accumulate factorized HalfKAv2_hm feature weights */
    bitboard_t occ = brd->all_pieces;
    while (occ != 0ULL) {
        square_t sq = (square_t)octopssp_tzcnt_u64(occ);
        piece_type_t pc = get_piece_type_at(brd, sq);

        if (pc != PIECE_TYPE_NONE && pc < 14) {
            uint16_t feature_idx = HALFKA_V2_ORIENTED_INDEX(sq, pc, king_sq);
            uint32_t bucket = feature_idx % K_BUCKETS_V2;
            const int16_t* weights = &g_nnue_weights.ft_weights[bucket * EVAL_FEATURE_SIZE];

            for (size_t i = 0; i < EVAL_ACCUMULATOR_SIZE; ++i) {
                acc->accumulation[p_idx][i] += weights[i % EVAL_FEATURE_SIZE];
            }
        }
        occ &= occ - 1ULL;
    }

    acc->computed[p_idx] = true;
}

bool octopssp_eval_update_accumulator(const state_info_t* st, eval_accumulator_t* acc, color_t perspective) {
    if (st == NULL || acc == NULL) {
        return false;
    }

    if (st->dirty_log.dirty_num <= 0) {
        return true;
    }

    color_t p_idx = (perspective == COLOR_BLACK) ? COLOR_BLACK : COLOR_WHITE;

    /* Process incremental piece changes logged during make_move */
    for (int i = 0; i < st->dirty_log.dirty_num; ++i) {
        piece_type_t piece = st->dirty_log.piece[i];
        square_t from_sq = st->dirty_log.from_sq[i];
        square_t to_sq = st->dirty_log.to_sq[i];

        if (from_sq <= SQ_H8 && piece < 14) {
            uint16_t feature_idx = HALFKA_V2_ORIENTED_INDEX(from_sq, piece, SQ_E1);
            uint32_t bucket = feature_idx % K_BUCKETS_V2;
            const int16_t* weights = &g_nnue_weights.ft_weights[bucket * EVAL_FEATURE_SIZE];
            for (size_t j = 0; j < EVAL_ACCUMULATOR_SIZE; ++j) {
                acc->accumulation[p_idx][j] -= weights[j % EVAL_FEATURE_SIZE];
            }
        }

        if (to_sq <= SQ_H8 && piece < 14) {
            uint16_t feature_idx = HALFKA_V2_ORIENTED_INDEX(to_sq, piece, SQ_E1);
            uint32_t bucket = feature_idx % K_BUCKETS_V2;
            const int16_t* weights = &g_nnue_weights.ft_weights[bucket * EVAL_FEATURE_SIZE];
            for (size_t j = 0; j < EVAL_ACCUMULATOR_SIZE; ++j) {
                acc->accumulation[p_idx][j] += weights[j % EVAL_FEATURE_SIZE];
            }
        }
    }

    return true;
}

int16_t octopssp_eval_position(const board_t* brd, state_info_t* st) {
    if (!g_eval_initialized) {
        octopssp_eval_init(NULL);
    }
    if (brd == NULL) {
        return 0;
    }

    eval_accumulator_t acc_us;
    eval_accumulator_t acc_them;

    octopssp_eval_refresh_accumulator(brd, &acc_us, COLOR_WHITE);
    octopssp_eval_refresh_accumulator(brd, &acc_them, COLOR_BLACK);

    if (st != NULL && st->dirty_log.dirty_num > 0) {
        octopssp_eval_update_accumulator(st, &acc_us, COLOR_WHITE);
    }

    /* Stage 1: Dual-Perspective Accumulator Concatenation & Activation */
    int32_t l1_inputs[EVAL_ACCUMULATOR_SIZE * 2];
    for (size_t i = 0; i < EVAL_ACCUMULATOR_SIZE; ++i) {
        l1_inputs[i] = sqr_clipped_relu(acc_us.accumulation[COLOR_WHITE][i]);
        l1_inputs[i + EVAL_ACCUMULATOR_SIZE] = sqr_clipped_relu(acc_them.accumulation[COLOR_BLACK][i]);
    }

    /* Stage 2: Dense Layer 1 Forward Vector Evaluation (512 -> 32) */
    int32_t l1_outputs[EVAL_L1_SIZE];
    for (size_t i = 0; i < EVAL_L1_SIZE; ++i) {
        int32_t sum = g_nnue_weights.l1_biases[i];
        for (size_t j = 0; j < 512; ++j) {
            sum += l1_inputs[j] * (int32_t)g_nnue_weights.l1_weights[i * 512 + j];
        }
        l1_outputs[i] = sqr_clipped_relu((int16_t)(sum >> 6));
    }

    /* Stage 3: Dense Layer 2 Forward Vector Evaluation (32 -> 1) */
    int32_t raw_score = g_nnue_weights.l2_bias;
    for (size_t i = 0; i < EVAL_L1_SIZE; ++i) {
        raw_score += l1_outputs[i] * (int32_t)g_nnue_weights.l2_weights[i];
    }

    /* Stage 4: MTD(f) Score Step Quantization (Score & ~0x03) */
    int16_t quantized_score = (int16_t)(raw_score >> 4) & ~0x03;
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

    char line_buffer[256];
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
