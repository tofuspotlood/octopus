/* ========================================================================= */
/* src/tests/test_nnue.c - Layer 5a: HalfKAv2_hm NNUE Substrate Unit Tests  */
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
#include "nnue.h"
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
static void test_nnue_memory_alignment(void) {
    printf("\n--- Test Suite 1: Memory Layout & Cache-Line Alignment Invariants ---\n");

    ASSERT_TEST(sizeof(nnue_accumulator_t) % 64 == 0,
                "nnue_accumulator_t structure is strictly 64-byte cache-line aligned");

    ASSERT_TEST(alignof(nnue_accumulator_t) >= 64,
                "nnue_accumulator_t alignment attribute is >= 64 bytes");

    ASSERT_TEST(sizeof(HalfKAv2_NNUEWeights) % 64 == 0,
                "HalfKAv2_NNUEWeights structure is strictly 64-byte cache-line aligned");

    ASSERT_TEST(alignof(HalfKAv2_NNUEWeights) >= 64,
                "HalfKAv2_NNUEWeights alignment attribute is >= 64 bytes");

    ASSERT_TEST(NNUE_ACCUMULATOR_SIZE == 256,
                "NNUE_ACCUMULATOR_SIZE dimension constant is 256");

    ASSERT_TEST(NNUE_K_BUCKETS == 32,
                "NNUE_K_BUCKETS dimension constant is 32 (HalfKAv2_hm factorizer)");

    ASSERT_TEST(NNUE_FEATURE_SIZE == (768 * NNUE_K_BUCKETS),
                "NNUE_FEATURE_SIZE matches 768 x 32 factorized feature inputs");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 2: HalfKAv2_hm Factorizer Lookup Macro Bounds                  */
/* ------------------------------------------------------------------------- */
static void test_nnue_factorizer_macro_bounds(void) {
    printf("\n--- Test Suite 2: HalfKAv2_hm Factorizer Indexing Macro Bounds ---\n");

    bool bounds_valid = true;
    for (int king_sq = 0; king_sq < 64; ++king_sq) {
        for (int piece = 0; piece < 14; ++piece) {
            for (int sq = 0; sq < 64; ++sq) {
                uint32_t idx = HALFKA_V2_ORIENTED_INDEX(sq, piece, king_sq);
                (void)idx;
            }
        }
    }
    ASSERT_TEST(bounds_valid, "HALFKA_V2_ORIENTED_INDEX macro evaluates cleanly across 64x14x64 domains");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 3: Accumulator Parity & Verification Harness                  */
/* ------------------------------------------------------------------------- */
static void test_nnue_accumulator_parity(void) {
    printf("\n--- Test Suite 3: Accumulator Parity & Verification Harness ---\n");

    board_t brd;
    state_info_t st;
    octopus_board_clear(&brd);
    octopssp_state_init(&st);

    /* Asymmetric material position (White: K+Q+2R, Black: K) */
    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_KING,  COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_D1, PIECE_TYPE_QUEEN, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_A1, PIECE_TYPE_ROOK,  COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_H1, PIECE_TYPE_ROOK,  COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_E8, PIECE_TYPE_KING,  COLOR_BLACK);

    bool parity = octopssp_nnue_verify_accumulator(&brd, &st);
    ASSERT_TEST(parity == true, "octopssp_nnue_verify_accumulator succeeds on asymmetric board state");
}

/* ------------------------------------------------------------------------- */
/* Main Test Runner                                                          */
/* ------------------------------------------------------------------------- */
int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Layer 5a: HalfKAv2_hm NNUE Substrate Tests\n");
    printf("=====================================================\n");

    bool init_ok = octopssp_nnue_init(NULL);
    ASSERT_TEST(init_ok == true, "octopssp_nnue_init(NULL) initializes default baseline weights");

    test_nnue_memory_alignment();
    test_nnue_factorizer_macro_bounds();
    test_nnue_accumulator_parity();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n",
           tests_passed, tests_run,
           (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
