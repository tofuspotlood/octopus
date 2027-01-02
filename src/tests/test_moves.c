/* ========================================================================= */
/* src/tests/test_moves.c - Layer 4B: Move Execution & Pin Legality Unit Tests */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "chess.h"
#include "types.h"
#include "bitboards.h"
#include "state_info.h"
#include "movegens.h"
#include "moves.h"
#include "zobrist.h"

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

static bool boards_are_equal(const board_t* b1, const board_t* b2) {
    if (!b1 || !b2) return false;
    return b1->pawns_white == b2->pawns_white &&
           b1->knights_white == b2->knights_white &&
           b1->bishops_white == b2->bishops_white &&
           b1->rooks_white == b2->rooks_white &&
           b1->queens_white == b2->queens_white &&
           b1->king_white == b2->king_white &&
           b1->pawns_black == b2->pawns_black &&
           b1->knights_black == b2->knights_black &&
           b1->bishops_black == b2->bishops_black &&
           b1->rooks_black == b2->rooks_black &&
           b1->queens_black == b2->queens_black &&
           b1->king_black == b2->king_black &&
           b1->all_pieces_white == b2->all_pieces_white &&
           b1->all_pieces_black == b2->all_pieces_black &&
           b1->all_pieces == b2->all_pieces &&
           b1->file_pieces == b2->file_pieces &&
           b1->a1h8_pieces == b2->a1h8_pieces &&
           b1->a8h1_pieces == b2->a8h1_pieces;
}

/* --- Test Suite 1: Pin Legality Guard Verification --- */
static void test_pin_legality_guard(void) {
    printf("\n--- Test Suite 1: Pin Legality Guard Verification ---\n");

    board_t brd;
    state_info_t st;
    move_picker_t picker;

    /* Setup White pin test position: White King E1, White Rook E2, Black Rook E8 */
    octopus_set_board_fen("4r3/8/8/8/8/8/4R3/4K3 w - - 0 1", &brd, &st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);

    uint16_t move_pinned_along = PACK_MOVE(SQ_E2, SQ_E5, FLAG_NORMAL);
    uint16_t move_pinned_off   = PACK_MOVE(SQ_E2, SQ_F2, FLAG_NORMAL);

    bool in_check1 = octopssp_leaves_king_in_check_white(&brd, move_pinned_along);
    bool in_check2 = octopssp_leaves_king_in_check_white(&brd, move_pinned_off);

    ASSERT_TEST(!in_check1, "Moving pinned rook along ray (E2->E5) is legal");
    ASSERT_TEST(in_check2,  "Stepping pinned rook off pin ray (E2->F2) leaves King in check");

    /* Setup Black pin test position: Black King E8, Black Bishop D7, White Queen A4 */
    octopus_set_board_fen("4k3/3b4/8/8/Q7/8/8/4K3 b - - 0 1", &brd, &st);
    octopssp_prep_stage2_movegens_black(&picker, &brd, &st, MOVE_NONE);

    uint16_t b_move_along = PACK_MOVE(SQ_D7, SQ_C6, FLAG_NORMAL);
    uint16_t b_move_off   = PACK_MOVE(SQ_D7, SQ_D5, FLAG_NORMAL);

    bool b_in_check1 = octopssp_leaves_king_in_check_black(&brd, b_move_along);
    bool b_in_check2 = octopssp_leaves_king_in_check_black(&brd, b_move_off);

    ASSERT_TEST(!b_in_check1, "Moving pinned bishop along diagonal ray (D7->C6) is legal");
    ASSERT_TEST(b_in_check2,  "Stepping pinned bishop off diagonal ray (D7->D5) leaves King in check");
}

/* --- Test Suite 2: Check Evasion Legality Verification --- */
static void test_check_evasion_legality(void) {
    printf("\n--- Test Suite 2: Check Evasion Legality Verification ---\n");

    board_t brd;
    state_info_t st;
    move_picker_t picker;

    /* Position: Black Rook E8 checks White King E1 */
    octopus_set_board_fen("4r3/8/8/8/8/2B5/3P4/R3K3 w - - 0 1", &brd, &st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(brd.checkers != 0ULL, "Active checkers mask correctly identifies Black Rook E8 checking King E1");

    uint16_t move_non_interpose = PACK_MOVE(SQ_D2, SQ_D3, FLAG_NORMAL);
    uint16_t move_interpose     = PACK_MOVE(SQ_C1, SQ_E3, FLAG_NORMAL);
    uint16_t move_king_escape   = PACK_MOVE(SQ_E1, SQ_F1, FLAG_NORMAL);
    uint16_t move_king_along    = PACK_MOVE(SQ_E1, SQ_E2, FLAG_NORMAL);
    uint16_t move_capture_chk   = PACK_MOVE(SQ_A1, SQ_E8, FLAG_NORMAL);

    ASSERT_TEST(octopssp_leaves_king_in_check_white(&brd, move_non_interpose), "Quiet move D2->D3 failing to address check leaves King in check");
    ASSERT_TEST(!octopssp_leaves_king_in_check_white(&brd, move_interpose),     "Interposing bishop on E3 blocking check ray is legal");
    ASSERT_TEST(!octopssp_leaves_king_in_check_white(&brd, move_king_escape),   "King stepping off check ray to F1 is legal");
    ASSERT_TEST(octopssp_leaves_king_in_check_white(&brd, move_king_along),     "King stepping along check ray to E2 leaves King in check");
    ASSERT_TEST(!octopssp_leaves_king_in_check_white(&brd, move_capture_chk),   "Capturing checking rook A1->E8 is legal");
}

/* --- Test Suite 3: En Passant Discovered Check Legality --- */
static void test_en_passant_discovered_check(void) {
    printf("\n--- Test Suite 3: En Passant Discovered Check Legality ---\n");

    board_t brd;
    state_info_t st;
    move_picker_t picker;

    /* Setup: White King A5, White Pawn C5, Black Pawn D5 (ep_sq D6), Black Rook H5, Black King E8 */
    octopus_set_board_fen("4k3/8/8/K1Pp3r/8/8/8/8 w - d6 0 1", &brd, &st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);

    uint16_t move_ep = PACK_MOVE(SQ_C5, SQ_D6, FLAG_EN_PASSANT);
    bool ep_leaves_check = octopssp_leaves_king_in_check_white(&brd, move_ep);

    /* En-passant capture exposing King on rank 5 to rank-pinning Rook H5 is illegal (returns true) */
    ASSERT_TEST(ep_leaves_check, "En-passant capture exposing King on rank 5 to rank-pinning Rook H5 is illegal");
}

/* --- Test Suite 4: Quiet Move Make and Unmake State Invariance --- */
static void test_make_unmake_quiet_moves(void) {
    printf("\n--- Test Suite 4: Quiet Move Make and Unmake State Invariance ---\n");

    board_t brd;
    state_info_t st;
    move_picker_t picker;

    octopus_set_board_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", &brd, &st);
    octopssp_prep_stage3_movegens_white(&picker, &brd, &st, MOVE_NONE);
    board_t orig_brd = brd;

    uint16_t move_e2e4 = PACK_MOVE(SQ_E2, SQ_E4, FLAG_NORMAL);
    state_info_t child_st;
    octopssp_make_move_white(&brd, move_e2e4, &child_st, &st);

    /* Prep child node state using Stage 3 prepper for Black */
    octopssp_prep_stage3_movegens_black(&picker, &brd, &child_st, MOVE_NONE);

    ASSERT_TEST(child_st.en_passant_sq == SQ_E3, "make_move_white sets en_passant_sq to E3 on double pawn push");
    ASSERT_TEST(child_st.halfmove_clock == 0,    "make_move_white resets halfmove_clock on pawn push");
    ASSERT_TEST(child_st.dirty_log.dirty_num == 1, "make_move_white records 1 dirty piece entry in log");
    ASSERT_TEST((brd.pawns_white & (1ULL << SQ_E4)) != 0ULL, "make_move_white updates pawns_white bitboard");
    ASSERT_TEST(child_st.zobrist == octopus_zobrist_calculate(&brd, &child_st), "make_move_white incremental Zobrist matches full calculation");
    ASSERT_TEST(octopus_board_check(&brd) == true, "make_move_white leaves board in 100% valid state");

    octopssp_unmake_move_white(&brd, move_e2e4, &child_st);
    octopssp_prep_stage3_movegens_white(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(octopus_board_check(&brd) == true, "unmake_move_white leaves board in 100% valid state");
    ASSERT_TEST(boards_are_equal(&brd, &orig_brd), "unmake_move_white restores board_t to 100% bit-identical original state");

    /* Black Move Test */
    board_t black_orig = brd;
    uint16_t move_g8f6 = PACK_MOVE(SQ_G8, SQ_F6, FLAG_NORMAL);
    state_info_t b_child_st;
    octopssp_make_move_black(&brd, move_g8f6, &b_child_st, &st);

    octopssp_prep_stage3_movegens_white(&picker, &brd, &b_child_st, MOVE_NONE);

    ASSERT_TEST((brd.knights_black & (1ULL << SQ_F6)) != 0ULL, "make_move_black moves knight to F6");
    ASSERT_TEST(b_child_st.zobrist == octopus_zobrist_calculate(&brd, &b_child_st), "make_move_black incremental Zobrist matches full calculation");
    ASSERT_TEST(octopus_board_check(&brd) == true, "make_move_black leaves board in 100% valid state");

    octopssp_unmake_move_black(&brd, move_g8f6, &b_child_st);
    octopssp_prep_stage3_movegens_black(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(octopus_board_check(&brd) == true, "unmake_move_black leaves board in 100% valid state");
    ASSERT_TEST(boards_are_equal(&brd, &black_orig), "unmake_move_black restores Black board_t to 100% bit-identical original state");
}

/* --- Test Suite 5: Captures Make and Unmake State Invariance --- */
static void test_make_unmake_captures(void) {
    printf("\n--- Test Suite 5: Captures Make and Unmake State Invariance ---\n");

    board_t brd;
    state_info_t st;
    move_picker_t picker;

    /* Setup capture position: White Pawn E4, Black Pawn E5, White King E1, Black King E8 */
    octopus_set_board_fen("rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2", &brd, &st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);
    board_t orig_brd = brd;

    uint16_t move_cap = PACK_MOVE(SQ_E4, SQ_E5, FLAG_NORMAL);
    state_info_t child_st;
    octopssp_make_move_white(&brd, move_cap, &child_st, &st);

    octopssp_prep_stage2_movegens_black(&picker, &brd, &child_st, MOVE_NONE);

    ASSERT_TEST(child_st.captured_piece == PIECE_TYPE_PAWN, "make_move_white identifies captured piece as PIECE_TYPE_PAWN");
    ASSERT_TEST(child_st.halfmove_clock == 0,              "make_move_white resets halfmove_clock on capture");
    ASSERT_TEST((brd.pawns_black & (1ULL << SQ_E5)) == 0ULL, "make_move_white removes captured Black pawn from E5");
    ASSERT_TEST(child_st.zobrist == octopus_zobrist_calculate(&brd, &child_st), "make_move_white capture Zobrist matches full calculation");
    ASSERT_TEST(octopus_board_check(&brd) == true,          "make_move_white leaves captured board in 100% valid state");

    octopssp_unmake_move_white(&brd, move_cap, &child_st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(octopus_board_check(&brd) == true,          "unmake_move_white leaves board in 100% valid state");
    ASSERT_TEST(boards_are_equal(&brd, &orig_brd),         "unmake_move_white restores capture board_t to 100% bit-identical original state");

    /* En Passant Capture Test (with Kings on E1 & E8) */
    octopus_set_board_fen("4k3/8/8/2pP4/8/8/8/4K3 w - c6 0 1", &brd, &st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);
    board_t ep_orig = brd;

    uint16_t move_ep = PACK_MOVE(SQ_D5, SQ_C6, FLAG_EN_PASSANT);
    state_info_t ep_child_st;
    octopssp_make_move_white(&brd, move_ep, &ep_child_st, &st);

    octopssp_prep_stage2_movegens_black(&picker, &brd, &ep_child_st, MOVE_NONE);

    ASSERT_TEST(ep_child_st.captured_piece == PIECE_TYPE_PAWN, "make_move_white sets captured_piece to PAWN on en-passant");
    ASSERT_TEST((brd.pawns_black & (1ULL << SQ_C5)) == 0ULL,   "make_move_white removes captured en-passant pawn from C5");
    ASSERT_TEST((brd.pawns_white & (1ULL << SQ_C6)) != 0ULL,   "make_move_white places White pawn on C6");
    ASSERT_TEST(ep_child_st.zobrist == octopus_zobrist_calculate(&brd, &ep_child_st), "make_move_white en-passant Zobrist matches full calculation");
    ASSERT_TEST(octopus_board_check(&brd) == true,            "make_move_white leaves en-passant board in 100% valid state");

    octopssp_unmake_move_white(&brd, move_ep, &ep_child_st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(octopus_board_check(&brd) == true,            "unmake_move_white leaves en-passant board in 100% valid state");
    ASSERT_TEST(boards_are_equal(&brd, &ep_orig),           "unmake_move_white restores en-passant board_t to 100% bit-identical original state");
}

/* --- Test Suite 6: Promotions Make and Unmake State Invariance --- */
static void test_make_unmake_promotions(void) {
    printf("\n--- Test Suite 6: Promotions Make and Unmake State Invariance ---\n");

    board_t brd;
    state_info_t st;
    move_picker_t picker;

    /* Setup Queen Promotion position: White Pawn on A7, Kings on E1 & E8 */
    octopus_set_board_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", &brd, &st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);
    board_t orig_brd = brd;

    uint16_t move_promo_q = PACK_MOVE(SQ_A7, SQ_A8, FLAG_PROMOTION_QUEEN);
    state_info_t child_st;
    octopssp_make_move_white(&brd, move_promo_q, &child_st, &st);

    octopssp_prep_stage2_movegens_black(&picker, &brd, &child_st, MOVE_NONE);

    ASSERT_TEST((brd.pawns_white & (1ULL << SQ_A7)) == 0ULL,  "make_move_white removes promoting pawn from A7");
    ASSERT_TEST((brd.queens_white & (1ULL << SQ_A8)) != 0ULL, "make_move_white places promoted Queen on A8");
    ASSERT_TEST(child_st.zobrist == octopus_zobrist_calculate(&brd, &child_st), "Queen promotion Zobrist matches full calculation");
    ASSERT_TEST(octopus_board_check(&brd) == true,           "make_move_white leaves Queen promotion board in 100% valid state");

    octopssp_unmake_move_white(&brd, move_promo_q, &child_st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(octopus_board_check(&brd) == true,           "unmake_move_white leaves board in 100% valid state");
    ASSERT_TEST(boards_are_equal(&brd, &orig_brd),          "unmake_move_white restores Queen promotion board_t to 100% bit-identical original state");

    /* Setup Knight Promotion position */
    uint16_t move_promo_n = PACK_MOVE(SQ_A7, SQ_A8, FLAG_PROMOTION_KNIGHT);
    state_info_t n_child_st;
    octopssp_make_move_white(&brd, move_promo_n, &n_child_st, &st);

    octopssp_prep_stage2_movegens_black(&picker, &brd, &n_child_st, MOVE_NONE);

    ASSERT_TEST((brd.knights_white & (1ULL << SQ_A8)) != 0ULL, "make_move_white places promoted Knight on A8");
    ASSERT_TEST(n_child_st.zobrist == octopus_zobrist_calculate(&brd, &n_child_st), "Knight promotion Zobrist matches full calculation");
    ASSERT_TEST(octopus_board_check(&brd) == true,            "make_move_white leaves Knight promotion board in 100% valid state");

    octopssp_unmake_move_white(&brd, move_promo_n, &n_child_st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(octopus_board_check(&brd) == true,            "unmake_move_white leaves board in 100% valid state");
    ASSERT_TEST(boards_are_equal(&brd, &orig_brd),           "unmake_move_white restores Knight promotion board_t to 100% bit-identical original state");
}

/* --- Test Suite 7: Castling Make and Unmake State Invariance --- */
static void test_make_unmake_castling(void) {
    printf("\n--- Test Suite 7: Castling Make and Unmake State Invariance ---\n");

    board_t brd;
    state_info_t st;
    move_picker_t picker;

    /* White Kingside Castling: King E1, Rook H1 */
    octopus_set_board_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", &brd, &st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);
    board_t orig_brd = brd;

    uint16_t move_castle_k = PACK_MOVE(SQ_E1, SQ_G1, FLAG_CASTLE_SHORT);
    state_info_t child_st;
    octopssp_make_move_white(&brd, move_castle_k, &child_st, &st);

    octopssp_prep_stage2_movegens_black(&picker, &brd, &child_st, MOVE_NONE);

    ASSERT_TEST((brd.king_white & (1ULL << SQ_G1)) != 0ULL,  "make_move_white moves White King to G1");
    ASSERT_TEST((brd.rooks_white & (1ULL << SQ_F1)) != 0ULL, "make_move_white moves White Rook H1 to F1");
    ASSERT_TEST((child_st.castling_rights & (CASTLE_SHORT_RIGHT_white | CASTLE_LONG_RIGHT_white)) == 0, "make_move_white revokes White castling rights");
    ASSERT_TEST(child_st.zobrist == octopus_zobrist_calculate(&brd, &child_st), "Castling Zobrist matches full calculation");
    ASSERT_TEST(octopus_board_check(&brd) == true,           "make_move_white leaves Kingside castled board in 100% valid state");

    octopssp_unmake_move_white(&brd, move_castle_k, &child_st);
    octopssp_prep_stage2_movegens_white(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(octopus_board_check(&brd) == true,           "unmake_move_white leaves board in 100% valid state");
    ASSERT_TEST(boards_are_equal(&brd, &orig_brd),          "unmake_move_white restores Kingside castling board_t to 100% bit-identical original state");

    /* Black Queenside Castling: King E8, Rook A8 */
    octopus_set_board_fen("r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1", &brd, &st);
    octopssp_prep_stage2_movegens_black(&picker, &brd, &st, MOVE_NONE);
    board_t black_orig = brd;

    uint16_t b_move_castle_q = PACK_MOVE(SQ_E8, SQ_C8, FLAG_CASTLE_LONG);
    state_info_t b_child_st;
    octopssp_make_move_black(&brd, b_move_castle_q, &b_child_st, &st);

    octopssp_prep_stage2_movegens_white(&picker, &brd, &b_child_st, MOVE_NONE);

    ASSERT_TEST((brd.king_black & (1ULL << SQ_C8)) != 0ULL,  "make_move_black moves Black King to C8");
    ASSERT_TEST((brd.rooks_black & (1ULL << SQ_D8)) != 0ULL, "make_move_black moves Black Rook A8 to D8");
    ASSERT_TEST(b_child_st.zobrist == octopus_zobrist_calculate(&brd, &b_child_st), "Black Queenside castling Zobrist matches full calculation");
    ASSERT_TEST(octopus_board_check(&brd) == true,           "make_move_black leaves Queenside castled board in 100% valid state");

    octopssp_unmake_move_black(&brd, b_move_castle_q, &b_child_st);
    octopssp_prep_stage2_movegens_black(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(octopus_board_check(&brd) == true,           "unmake_move_black leaves board in 100% valid state");
    ASSERT_TEST(boards_are_equal(&brd, &black_orig),         "unmake_move_black restores Queenside castling board_t to 100% bit-identical original state");
}

int main(void) {
    octopssp_init_bitboards();
    octopus_zobrist_init();

    printf("=====================================================\n");
    printf("  OctoPSSP Layer 4B: Move Execution & Legality Suite  \n");
    printf("=====================================================\n");

    test_pin_legality_guard();
    test_check_evasion_legality();
    test_en_passant_discovered_check();
    test_make_unmake_quiet_moves();
    test_make_unmake_captures();
    test_make_unmake_promotions();
    test_make_unmake_castling();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", tests_passed, tests_run,
           (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? EXIT_SUCCESS : EXIT_FAILURE;
}
