/* =========================================================================
 * tests/test_makemove.c - Layer 4B MakeMove, UnmakeMove & Pin Guard Suite
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>

#if __has_include("types.h")
#include "types.h"
#else
#include "../src/octopssp/include/types.h"
#endif

#if __has_include("bitboards.h")
#include "bitboards.h"
#else
#include "../src/octopssp/include/bitboards.h"
#endif

#if __has_include("state_info.h")
#include "state_info.h"
#else
#include "../src/octopssp/include/state_info.h"
#endif

#if __has_include("movegens.h")
#include "movegens.h"
#else
#include "../src/octopssp/include/movegens.h"
#endif

#if __has_include("moves.h")
#include "moves.h"
#else
#include "../src/octopssp/include/moves.h"
#endif

#if __has_include("chess.h")
#include "chess.h"
#else
#include "../src/include/chess.h"
#endif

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

/* Clean Board Setup Helper using High-Level API */
static void setup_start_position(board_t* brd, state_info_t* st) {
    octopus_board_clear(brd);
    octopssp_state_init(st);

    /* White Pawns */
    octopus_board_set_piece(brd, SQ_A2, PIECE_TYPE_PAWN, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_B2, PIECE_TYPE_PAWN, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_C2, PIECE_TYPE_PAWN, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_D2, PIECE_TYPE_PAWN, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_E2, PIECE_TYPE_PAWN, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_F2, PIECE_TYPE_PAWN, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_G2, PIECE_TYPE_PAWN, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_H2, PIECE_TYPE_PAWN, COLOR_WHITE);

    /* White Pieces */
    octopus_board_set_piece(brd, SQ_A1, PIECE_TYPE_ROOK,   COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_B1, PIECE_TYPE_KNIGHT, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_C1, PIECE_TYPE_BISHOP, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_D1, PIECE_TYPE_QUEEN,  COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_E1, PIECE_TYPE_KING,   COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_F1, PIECE_TYPE_BISHOP, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_G1, PIECE_TYPE_KNIGHT, COLOR_WHITE);
    octopus_board_set_piece(brd, SQ_H1, PIECE_TYPE_ROOK,   COLOR_WHITE);

    /* Black Pawns */
    octopus_board_set_piece(brd, SQ_A7, PIECE_TYPE_PAWN, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_B7, PIECE_TYPE_PAWN, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_C7, PIECE_TYPE_PAWN, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_D7, PIECE_TYPE_PAWN, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_E7, PIECE_TYPE_PAWN, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_F7, PIECE_TYPE_PAWN, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_G7, PIECE_TYPE_PAWN, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_H7, PIECE_TYPE_PAWN, COLOR_BLACK);

    /* Black Pieces */
    octopus_board_set_piece(brd, SQ_A8, PIECE_TYPE_ROOK,   COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_B8, PIECE_TYPE_KNIGHT, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_C8, PIECE_TYPE_BISHOP, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_D8, PIECE_TYPE_QUEEN,  COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_E8, PIECE_TYPE_KING,   COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_F8, PIECE_TYPE_BISHOP, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_G8, PIECE_TYPE_KNIGHT, COLOR_BLACK);
    octopus_board_set_piece(brd, SQ_H8, PIECE_TYPE_ROOK,   COLOR_BLACK);

    st->castling_rights = 0x0F; /* WK, WQ, BK, BQ */
    st->zobrist = 0x123456789ABCDEF0ULL;
}

/* -------------------------------------------------------------------------
 * Test Suite 1: Quiet Moves & Occupancy Synchronization
 * ------------------------------------------------------------------------- */
static void test_quiet_make_move(void) {
    printf("\n--- Test Suite 1: Quiet Move Mutations ---\n");

    board_t brd;
    state_info_t root_st, child_st;
    setup_start_position(&brd, &root_st);

    /* Move E2 -> E4 (Double Pawn Push) */
    uint16_t move_e2e4 = PACK_MOVE(SQ_E2, SQ_E4, FLAG_NORMAL);
    octopssp_make_move_white(&brd, move_e2e4, &child_st, &root_st);

    ASSERT_TEST((brd.pawns_white & (1ULL << SQ_E2)) == 0ULL, "White pawn cleared from E2");
    ASSERT_TEST((brd.pawns_white & (1ULL << SQ_E4)) != 0ULL, "White pawn set on E4");
    ASSERT_TEST((brd.all_pieces_white & (1ULL << SQ_E2)) == 0ULL, "White occupancy cleared from E2");
    ASSERT_TEST((brd.all_pieces_white & (1ULL << SQ_E4)) != 0ULL, "White occupancy set on E4");
    ASSERT_TEST((brd.all_pieces & (1ULL << SQ_E2)) == 0ULL, "Master occupancy cleared from E2");
    ASSERT_TEST((brd.all_pieces & (1ULL << SQ_E4)) != 0ULL, "Master occupancy set on E4");

    /* Stack linkage & state history validation */
    ASSERT_TEST(child_st.previous == &root_st, "Child state links to root state");
    ASSERT_TEST(child_st.en_passant_sq == SQ_E3, "Double push sets En Passant target square to E3");
    ASSERT_TEST(child_st.halfmove_clock == 0, "Pawn move resets halfmove clock to 0");
    ASSERT_TEST(child_st.game_ply == 1, "Game ply increments to 1");

    /* Deferred NNUE dirty log validation */
    ASSERT_TEST(child_st.dirty_log.dirty_num == 1, "Dirty log records exactly 1 modified piece");
    ASSERT_TEST(child_st.dirty_log.piece[0] == PIECE_TYPE_PAWN, "Dirty log records PIECE_TYPE_PAWN");
    ASSERT_TEST(child_st.dirty_log.from_sq[0] == SQ_E2, "Dirty log records origin SQ_E2");
    ASSERT_TEST(child_st.dirty_log.to_sq[0] == SQ_E4, "Dirty log records destination SQ_E4");
}

/* -------------------------------------------------------------------------
 * Test Suite 2: Captures & Material Log
 * ------------------------------------------------------------------------- */
static void test_capture_make_move(void) {
    printf("\n--- Test Suite 2: Capture Mutations & Material Log ---\n");

    board_t brd;
    state_info_t root_st, child_st;
    setup_start_position(&brd, &root_st);

    /* Place White Knight on E4 and Black Pawn on D6 using clean helper API */
    octopus_board_set_piece(&brd, SQ_E4, PIECE_TYPE_KNIGHT, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_D6, PIECE_TYPE_PAWN,   COLOR_BLACK);

    /* Execute White Knight capture E4xD6 */
    uint16_t move_cap = PACK_MOVE(SQ_E4, SQ_D6, FLAG_NORMAL);
    octopssp_make_move_white(&brd, move_cap, &child_st, &root_st);

    ASSERT_TEST((brd.knights_white & (1ULL << SQ_E4)) == 0ULL, "White Knight cleared from E4");
    ASSERT_TEST((brd.knights_white & (1ULL << SQ_D6)) != 0ULL, "White Knight set on D6");
    ASSERT_TEST((brd.pawns_black & (1ULL << SQ_D6)) == 0ULL, "Captured Black Pawn cleared from D6");
    ASSERT_TEST((brd.all_pieces_black & (1ULL << SQ_D6)) == 0ULL, "Black occupancy cleared from D6");

    ASSERT_TEST(child_st.captured_piece == PIECE_TYPE_PAWN, "st->captured_piece records PIECE_TYPE_PAWN");
    ASSERT_TEST(child_st.dirty_log.dirty_num == 2, "Dirty log records 2 piece mutations for capture");
}

/* -------------------------------------------------------------------------
 * Test Suite 3: Special Move Rules (Castling, En Passant, Promotion)
 * ------------------------------------------------------------------------- */
static void test_special_moves(void) {
    printf("\n--- Test Suite 3: Special Move Rules ---\n");

    board_t brd;
    state_info_t root_st, child_st;
    setup_start_position(&brd, &root_st);

    /* Clear F1 and G1 for White Short Castle using set_piece NONE */
    octopus_board_set_piece(&brd, SQ_F1, PIECE_TYPE_NONE, COLOR_NONE);
    octopus_board_set_piece(&brd, SQ_G1, PIECE_TYPE_NONE, COLOR_NONE);

    uint16_t castle_short = PACK_MOVE(SQ_E1, SQ_G1, FLAG_CASTLE_SHORT);
    octopssp_make_move_white(&brd, castle_short, &child_st, &root_st);

    ASSERT_TEST((brd.king_white & (1ULL << SQ_G1)) != 0ULL, "White King placed on G1");
    ASSERT_TEST((brd.rooks_white & (1ULL << SQ_H1)) == 0ULL, "White Rook cleared from H1");
    ASSERT_TEST((brd.rooks_white & (1ULL << SQ_F1)) != 0ULL, "White Rook placed on F1");
    ASSERT_TEST((child_st.castling_rights & 0x03) == 0, "White castling rights cleared after King move");

    /* Queen Promotion Test */
    setup_start_position(&brd, &root_st);
    octopus_board_set_piece(&brd, SQ_E7, PIECE_TYPE_PAWN, COLOR_WHITE);

    uint16_t move_promo = PACK_MOVE(SQ_E7, SQ_E8, FLAG_PROMOTION_QUEEN);
    octopssp_make_move_white(&brd, move_promo, &child_st, &root_st);

    ASSERT_TEST((brd.pawns_white & (1ULL << SQ_E7)) == 0ULL, "Promoted pawn cleared from E7");
    ASSERT_TEST((brd.queens_white & (1ULL << SQ_E8)) != 0ULL, "Promoted Queen placed on E8");
    ASSERT_TEST(child_st.dirty_log.dirty_num == 2, "Promotion logs 2 dirty tuples (Pawn removal + Queen addition)");
}

/* -------------------------------------------------------------------------
 * Test Suite 4: Fast 1-Cycle Pin Legality Guards
 * ------------------------------------------------------------------------- */
static void test_pin_legality_guard(void) {
    printf("\n--- Test Suite 4: Fast Pin Legality Guards ---\n");

    board_t brd;
    state_info_t root_st, st;
    setup_start_position(&brd, &root_st);
    octopssp_state_init(&st);

    /* 1. Unpinned piece in non-check position -> Fast path returns false in 1 cycle */
    uint16_t move_e2e4 = PACK_MOVE(SQ_E2, SQ_E4, FLAG_NORMAL);
    bool in_check1 = octopssp_leaves_king_in_check_white(&brd, move_e2e4, &st);
    ASSERT_TEST(in_check1 == false, "Unpinned E2-E4 move evaluates to legal in 1 clock cycle");

    /* 2. Pinned piece moving off pin ray -> Must evaluate to illegal (true) */
    st.pinned_pieces = (1ULL << SQ_E2);
    st.pin_ray[SQ_E2] = (1ULL << SQ_E1) | (1ULL << SQ_E2) | (1ULL << SQ_E3) | (1ULL << SQ_E4) | (1ULL << SQ_E8);

    uint16_t move_pinned_off = PACK_MOVE(SQ_E2, SQ_D3, FLAG_NORMAL);
    bool in_check2 = octopssp_leaves_king_in_check_white(&brd, move_pinned_off, &st);
    ASSERT_TEST(in_check2 == true, "Pinned piece stepping off pin ray detected as illegal");

    /* 3. Pinned piece stepping strictly along pin ray -> Evaluates to legal (false) */
    uint16_t move_pinned_along = PACK_MOVE(SQ_E2, SQ_E3, FLAG_NORMAL);
    bool in_check3 = octopssp_leaves_king_in_check_white(&brd, move_pinned_along, &st);
    ASSERT_TEST(in_check3 == false, "Pinned piece stepping along pin ray evaluates as legal");
}

/* -------------------------------------------------------------------------
 * Test Suite 5: Unmake Move Round-Trip Symmetry
 * ------------------------------------------------------------------------- */
static void test_unmake_move_roundtrip(void) {
    printf("\n--- Test Suite 5: Unmake Move Round-Trip Symmetry ---\n");

    board_t brd, initial_brd;
    state_info_t root_st, child_st;
    setup_start_position(&brd, &root_st);
    initial_brd = brd;

    /* 1. Quiet Move E2 -> E4 */
    uint16_t move_quiet = PACK_MOVE(SQ_E2, SQ_E4, FLAG_NORMAL);
    octopssp_make_move_white(&brd, move_quiet, &child_st, &root_st);
    octopssp_unmake_move_white(&brd, move_quiet, &child_st);

    ASSERT_TEST(brd.all_pieces_white == initial_brd.all_pieces_white, "Unmake E2-E4 restores White occupancy");
    ASSERT_TEST(brd.all_pieces == initial_brd.all_pieces, "Unmake E2-E4 restores master occupancy");
    ASSERT_TEST(brd.pawns_white == initial_brd.pawns_white, "Unmake E2-E4 restores pawn bitboard");

    /* 2. Capture Move E4xD6 */
    setup_start_position(&brd, &root_st);
    octopus_board_set_piece(&brd, SQ_E4, PIECE_TYPE_KNIGHT, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_D6, PIECE_TYPE_PAWN,   COLOR_BLACK);
    initial_brd = brd;

    uint16_t move_cap = PACK_MOVE(SQ_E4, SQ_D6, FLAG_NORMAL);
    octopssp_make_move_white(&brd, move_cap, &child_st, &root_st);
    octopssp_unmake_move_white(&brd, move_cap, &child_st);

    ASSERT_TEST(brd.knights_white == initial_brd.knights_white, "Unmake E4xD6 restores White Knight on E4");
    ASSERT_TEST(brd.pawns_black == initial_brd.pawns_black, "Unmake E4xD6 restores Black Pawn on D6");
    ASSERT_TEST(brd.all_pieces_black == initial_brd.all_pieces_black, "Unmake E4xD6 restores Black occupancy");

    /* 3. Promotion Move E7->E8=Q */
    setup_start_position(&brd, &root_st);
    octopus_board_set_piece(&brd, SQ_E7, PIECE_TYPE_PAWN, COLOR_WHITE);
    initial_brd = brd;

    uint16_t move_promo = PACK_MOVE(SQ_E7, SQ_E8, FLAG_PROMOTION_QUEEN);
    octopssp_make_move_white(&brd, move_promo, &child_st, &root_st);
    octopssp_unmake_move_white(&brd, move_promo, &child_st);

    ASSERT_TEST(brd.queens_white == initial_brd.queens_white, "Unmake E7-E8=Q removes promoted Queen from E8");
    ASSERT_TEST(brd.pawns_white == initial_brd.pawns_white, "Unmake E7-E8=Q restores White Pawn on E7");

    /* 4. Short Castle E1->G1 */
    setup_start_position(&brd, &root_st);
    octopus_board_set_piece(&brd, SQ_F1, PIECE_TYPE_NONE, COLOR_NONE);
    octopus_board_set_piece(&brd, SQ_G1, PIECE_TYPE_NONE, COLOR_NONE);
    initial_brd = brd;

    uint16_t castle_short = PACK_MOVE(SQ_E1, SQ_G1, FLAG_CASTLE_SHORT);
    octopssp_make_move_white(&brd, castle_short, &child_st, &root_st);
    octopssp_unmake_move_white(&brd, castle_short, &child_st);

    ASSERT_TEST(brd.king_white == initial_brd.king_white, "Unmake Short Castle restores White King to E1");
    ASSERT_TEST(brd.rooks_white == initial_brd.rooks_white, "Unmake Short Castle restores White Rook to H1");
}

int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Kernel: MakeMove & Pin Guard Test Suite   \n");
    printf("=====================================================\n");

    octopssp_init_bitboards();

    test_quiet_make_move();
    test_capture_make_move();
    test_special_moves();
    test_pin_legality_guard();
    test_unmake_move_roundtrip();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", 
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}

