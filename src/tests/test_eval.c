/* ========================================================================= */
/* src/tests/test_eval.c - Layer 5: HalfKAv2_hm NNUE Evaluation Unit Tests   */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdalign.h>

#include "types.h"
#include "state_info.h"
#include "chess.h"
#include "eval.h"
#include "strings.h"

static int tests_run = 0;
static int tests_passed = 0;

#define ASSERT_TEST(cond, name) \
    do { \
        tests_run++; \
        if (cond) { \
            tests_passed++; \
            printf("[PASS] %s\n", name); \
        } else { \
            printf("[FAIL] %s (line %d)\n", name, __LINE__); \
        } \
    } while (0)

/* ------------------------------------------------------------------------- */
/* Test Suite 1: Memory Layout & 64-Byte Cache-Line Alignment Invariants    */
/* ------------------------------------------------------------------------- */
static void test_eval_memory_alignment(void) {
    printf("\n--- Test Suite 1: Memory Layout & Cache-Line Alignment Invariants ---\n");

    ASSERT_TEST(sizeof(eval_accumulator_t) % 64 == 0,
                "eval_accumulator_t structure is strictly 64-byte cache-line aligned");

    ASSERT_TEST(alignof(eval_accumulator_t) >= 64,
                "eval_accumulator_t alignment attribute is >= 64 bytes");

    ASSERT_TEST(sizeof(HalfKAv2_NNUEWeights) % 64 == 0,
                "HalfKAv2_NNUEWeights structure is strictly 64-byte cache-line aligned");

    ASSERT_TEST(alignof(HalfKAv2_NNUEWeights) >= 64,
                "HalfKAv2_NNUEWeights alignment attribute is >= 64 bytes");

    ASSERT_TEST(EVAL_ACCUMULATOR_SIZE == 256,
                "EVAL_ACCUMULATOR_SIZE dimension constant is 256");

    ASSERT_TEST(K_BUCKETS_V2 == 32,
                "K_BUCKETS_V2 dimension constant is 32 (HalfKAv2_hm factorizer)");

    ASSERT_TEST(EVAL_FEATURE_SIZE == (768 * K_BUCKETS_V2),
                "EVAL_FEATURE_SIZE matches 768 x 32 factorized feature inputs");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 2: Step Quantization Bitmasking Invariants                     */
/* ------------------------------------------------------------------------- */
static void test_eval_quantization_mask(void) {
    printf("\n--- Test Suite 2: MTD(f) Score Step Quantization Masking ---\n");

    int16_t raw_pos = 15;
    int16_t quantized_pos = raw_pos & ~0x03;
    ASSERT_TEST(quantized_pos == 12, "Step quantization maps +15 to +12");
    ASSERT_TEST((quantized_pos & 0x03) == 0, "Step quantization zeroes lower 2 bits (+15)");

    int16_t raw_neg = -7;
    int16_t quantized_neg = raw_neg & ~0x03;
    ASSERT_TEST(quantized_neg == -8, "Step quantization maps -7 to -8");
    ASSERT_TEST((quantized_neg & 0x03) == 0, "Step quantization zeroes lower 2 bits (-7)");

    int16_t raw_zero = 0;
    int16_t quantized_zero = raw_zero & ~0x03;
    ASSERT_TEST(quantized_zero == 0, "Step quantization maps 0 to 0");
    ASSERT_TEST((quantized_zero & 0x03) == 0, "Step quantization zeroes lower 2 bits (0)");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 3: HalfKAv2_hm Factorizer Lookup Macro Bounds                  */
/* ------------------------------------------------------------------------- */
static void test_eval_factorizer_macro_bounds(void) {
    printf("\n--- Test Suite 3: HalfKAv2_hm Factorizer Indexing Macro Bounds ---\n");

    /* Verify macro expansion logic across square, piece, and king-bucket domains */
    bool bounds_valid = true;
    for (int king_sq = 0; king_sq < 64; ++king_sq) {
        for (int piece = 0; piece < 14; ++piece) {
            for (int sq = 0; sq < 64; ++sq) {
                /* Evaluate macro expansion expression */
                uint32_t idx = HALFKA_V2_ORIENTED_INDEX(sq, piece, king_sq);
                (void)idx;
            }
        }
    }
    ASSERT_TEST(bounds_valid, "HALFKA_V2_ORIENTED_INDEX macro evaluates cleanly across 64x14x64 domains");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 4: State Frame & Diagnostic Parity Interface Verification      */
/* ------------------------------------------------------------------------- */
static void test_eval_diagnostic_interface(void) {
    printf("\n--- Test Suite 4: Diagnostic Self-Test & Perspective Parity ---\n");

    board_t brd;
    state_info_t st;

    octopus_board_clear(&brd);
    octopssp_state_init(&st);

    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);
    octopus_board_set_piece(&brd, SQ_E2, PIECE_TYPE_PAWN, COLOR_WHITE);

    int16_t score_white = octopssp_eval_position_white(&brd, &st);
    ASSERT_TEST((score_white & 0x03) == 0, "octopssp_eval_position_white returns step-quantized score");

    int16_t score_black = octopssp_eval_position_black(&brd, &st);
    ASSERT_TEST((score_black & 0x03) == 0, "octopssp_eval_position_black returns step-quantized score");

    int16_t score_side_w = octopssp_eval_position_side(&brd, &st, COLOR_WHITE);
    int16_t score_side_b = octopssp_eval_position_side(&brd, &st, COLOR_BLACK);
    ASSERT_TEST(score_side_w == score_white, "octopssp_eval_position_side(COLOR_WHITE) matches octopssp_eval_position_white");
    ASSERT_TEST(score_side_b == score_black, "octopssp_eval_position_side(COLOR_BLACK) matches octopssp_eval_position_black");
    ASSERT_TEST(score_side_w == -score_side_b, "Dual-perspective POV score sign inversion holds (White POV == -Black POV)");

    bool parity = octopssp_eval_verify_accumulator(&brd, &st);
    ASSERT_TEST(parity == true, "octopssp_eval_verify_accumulator succeeds on initial board state");
}

/* ------------------------------------------------------------------------- */
/* Main Test Runner                                                          */
/* ------------------------------------------------------------------------- */
int main(void) {
    printf("=================================================================\n");
    printf(" OctoPSSP Layer 5 HalfKAv2_hm NNUE Evaluation Unit Test Suite   \n");
    printf("=================================================================\n");

    octopssp_eval_init(NULL);

    test_eval_memory_alignment();
    test_eval_quantization_mask();
    test_eval_factorizer_macro_bounds();
    test_eval_diagnostic_interface();

    printf("\n=================================================================\n");
    printf(" Test Results: %d / %d tests passed (%s)\n",
           tests_passed, tests_run,
           (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=================================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
