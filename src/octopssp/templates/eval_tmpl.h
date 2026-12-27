/* =========================================================================
 * src/octopssp/templates/eval_tmpl.h - Layer 5: Perspective-Split NNUE Template
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "macro_utils.h"

int16_t PLAYER(octopssp_eval_position)(const board_t* brd, state_info_t* st) {
    if (!g_nnue_initialized) {
        octopssp_eval_init(NULL);
    }
    if (brd == NULL) {
        return 0;
    }

    nnue_accumulator_t acc_us;
    nnue_accumulator_t acc_them;

    /* Reconcile or refresh accumulators relative to perspective */
    octopssp_nnue_refresh_accumulator(brd, &acc_us, PLAYER_COLOR_VAL);
    octopssp_nnue_refresh_accumulator(brd, &acc_them, OPPONENT_COLOR_VAL);

    if (st != NULL && st->dirty_log.dirty_num > 0) {
        octopssp_nnue_update_accumulator(st, &acc_us, PLAYER_COLOR_VAL);
    }

    /* Stage 1: Dual-Perspective Accumulator Concatenation & Activation */
    int32_t l1_inputs[NNUE_ACCUMULATOR_SIZE * 2];
    for (size_t i = 0; i < NNUE_ACCUMULATOR_SIZE; ++i) {
        l1_inputs[i] = sqr_clipped_relu(acc_us.accumulation[PLAYER_COLOR_VAL][i]);
        l1_inputs[i + NNUE_ACCUMULATOR_SIZE] = sqr_clipped_relu(acc_them.accumulation[OPPONENT_COLOR_VAL][i]);
    }

    /* Stage 2: Dense Layer 1 Forward Vector Evaluation (512 -> 32) */
    int32_t l1_outputs[NNUE_L1_SIZE];
    for (size_t i = 0; i < NNUE_L1_SIZE; ++i) {
        int32_t sum = g_nnue_weights.l1_biases[i];
        for (size_t j = 0; j < 512; ++j) {
            sum += l1_inputs[j] * (int32_t)g_nnue_weights.l1_weights[i * 512 + j];
        }
        l1_outputs[i] = sqr_clipped_relu((int16_t)(sum >> 6));
    }

    /* Stage 3: Dense Layer 2 Forward Vector Evaluation (32 -> 1) */
    int32_t raw_score = g_nnue_weights.l2_bias;
    for (size_t i = 0; i < NNUE_L1_SIZE; ++i) {
        raw_score += l1_outputs[i] * (int32_t)g_nnue_weights.l2_weights[i];
    }

    /* Stage 4: MTD(f) Score Step Quantization (Score & ~0x03) */
    int16_t score_val = (int16_t)(raw_score >> 4);
    int16_t quantized_score = (score_val >= 0)
        ? (int16_t)(score_val & ~0x03)
        : (int16_t)(-((-score_val) & ~0x03));

    /* Return point-of-view evaluation score directly */
    return quantized_score;
}
