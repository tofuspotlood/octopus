/* ========================================================================= */
/* src/tests/test_eval.c - Layer 5b: NNUE Evaluation Wrapper Unit Tests     */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>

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

static void setup_startpos(board_t* brd) {
    octopus_board_clear(brd);

    /* White pieces */
    octopus_board_set_piece(brd, SQ_A1, PIECE_TYPE_ROOK,   COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_B1, PIECE_TYPE_KNIGHT, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_C1, PIECE_TYPE_BISHOP, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_D1, PIECE_TYPE_QUEEN,  COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_E1, PIECE_TYPE_KING,   COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_F1, PIECE_TYPE_BISHOP, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_G1, PIECE_TYPE_KNIGHT, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_H1, PIECE_TYPE_ROOK,   COLOR_WHITE);
    for (int file = 0; file < 8; file++) {
        octopus_board_set_piece(brd, SQ_A2 + file, PIECE_TYPE_PAWN, COLOR_WHITE);
    }

    /* Black pieces */
    octopus_board_set_piece(brd, SQ_A8, PIECE_TYPE_ROOK,   COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_B8, PIECE_TYPE_KNIGHT, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_C8, PIECE_TYPE_BISHOP, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_D8, PIECE_TYPE_QUEEN,  COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_E8, PIECE_TYPE_KING,   COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_F8, PIECE_TYPE_BISHOP, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_G8, PIECE_TYPE_KNIGHT, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_H8, PIECE_TYPE_ROOK,   COLOR_BLACK);
    for (int file = 0; file < 8; file++) {
        octopus_board_set_piece(brd, SQ_A7 + file, PIECE_TYPE_PAWN, COLOR_BLACK);
    }
}

/* ------------------------------------------------------------------------- */
/* Test Suite 1: Material & Position Differential Sensitivity               */
/* ------------------------------------------------------------------------- */
static void test_eval_differential_sensitivity(void) {
    printf("\n--- Test Suite 1: Material & Position Differential Sensitivity ---\n");

    board_t brd_bare, brd_queen, brd_start, brd_start_no_bq;
    state_info_t st;
    octopssp_state_init(&st);

    /* 1. Endgame Differential: Bare Kings vs Bare Kings + White Queen on d1 */
    octopus_board_clear(&brd_bare);
    octopus_board_set_piece(&brd_bare, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&brd_bare, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);
    int16_t score_bare = octopssp_eval_position_white(&brd_bare, &st);

    octopus_board_clear(&brd_queen);
    octopus_board_set_piece(&brd_queen, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&brd_queen, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);
    octopus_board_set_piece(&brd_queen, SQ_D1, PIECE_TYPE_QUEEN, COLOR_WHITE);
    int16_t score_queen = octopssp_eval_position_white(&brd_queen, &st);

    /* 2. Middlegame Differential: Full Startpos vs Startpos with Black Queen removed */
    setup_startpos(&brd_start);
    int16_t score_start = octopssp_eval_position_white(&brd_start, &st);

    setup_startpos(&brd_start_no_bq);
    octopus_board_set_piece(&brd_start_no_bq, SQ_D8, PIECE_TYPE_NONE, COLOR_NONE);
    int16_t score_start_no_bq = octopssp_eval_position_white(&brd_start_no_bq, &st);

    ASSERT_TEST(score_queen > score_bare, "Adding White Queen strictly increases score over bare kings");
    ASSERT_TEST(score_start_no_bq > score_start, "Removing Black Queen from startpos strictly increases White score");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 2: Non-Zero Perspective Parity & Dual-POV Inversion           */
/* ------------------------------------------------------------------------- */
static void test_eval_perspective_parity(void) {
    printf("\n--- Test Suite 2: Non-Zero Perspective Parity & Dual-POV Inversion ---\n");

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

    int16_t score_w = octopssp_eval_position_white(&brd, &st);
    int16_t score_b = octopssp_eval_position_black(&brd, &st);
    int16_t score_side_w = octopssp_eval_position_side(&brd, &st, COLOR_WHITE);
    int16_t score_side_b = octopssp_eval_position_side(&brd, &st, COLOR_BLACK);

    /* Gate 1: Non-Zero Prerequisite Gate */
    ASSERT_TEST(score_w != 0, "White perspective evaluation score is strictly non-zero");
    ASSERT_TEST(score_b != 0, "Black perspective evaluation score is strictly non-zero");

    /* Gate 2: Dispatcher Routine Parity */
    ASSERT_TEST(score_side_w == score_w, "octopssp_eval_position_side(COLOR_WHITE) matches octopssp_eval_position_white");
    ASSERT_TEST(score_side_b == score_b, "octopssp_eval_position_side(COLOR_BLACK) matches octopssp_eval_position_black");

    /* Gate 3: Dual-Perspective Sign Inversion */
    ASSERT_TEST(score_side_w == -score_side_b, "Dual-perspective POV score sign inversion holds (score_w == -score_b != 0)");
}

/* ------------------------------------------------------------------------- */
/* Main Test Runner                                                          */
/* ------------------------------------------------------------------------- */
int main(void) {
    printf("=================================================================\n");
    printf(" OctoPSSP Layer 5b NNUE Evaluation Wrapper Unit Test Suite       \n");
    printf("=================================================================\n");

    bool init_ok = octopssp_eval_init(NULL);
    ASSERT_TEST(init_ok == true, "octopssp_eval_init(NULL) initializes default baseline weights");

    test_eval_differential_sensitivity();
    test_eval_perspective_parity();

    printf("\n=================================================================\n");
    printf(" Test Results: %d / %d tests passed (%s)\n",
           tests_passed, tests_run,
           (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=================================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
