/* ========================================================================= */
/* tests/test_chess.c - Layer 1: Chess Utility Kernel Verification Suite    */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <string.h>

#include "chess.h"
#include "bitboards.h"
#include "state_info.h"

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

static void test_board_clear(void) {
    printf("\n--- Test Suite 1: Board Clear Verification ---\n");

    board_t brd;
    /* Fill with junk to test zeroing */
    brd.all_pieces = 0xFFFFFFFFFFFFFFFFULL;
    brd.all_pieces_white = 0xFFFFFFFFFFFFFFFFULL;
    brd.all_pieces_black = 0xFFFFFFFFFFFFFFFFULL;
    brd.all_attacks_white = 0xFFFFFFFFFFFFFFFFULL;
    brd.all_attacks_black = 0xFFFFFFFFFFFFFFFFULL;
    brd.zobrist = 0xFFFFFFFFFFFFFFFFULL;

    octopus_board_clear(&brd);

    ASSERT_TEST(brd.all_pieces == 0ULL, "octopus_board_clear zeroes all_pieces");
    ASSERT_TEST(brd.all_pieces_white == 0ULL, "octopus_board_clear zeroes all_pieces_white");
    ASSERT_TEST(brd.all_pieces_black == 0ULL, "octopus_board_clear zeroes all_pieces_black");
    ASSERT_TEST(brd.pawns_white == 0ULL, "octopus_board_clear zeroes pawns_white");
    ASSERT_TEST(brd.king_black == 0ULL, "octopus_board_clear zeroes king_black");
    ASSERT_TEST(brd.file_pieces == 0ULL, "octopus_board_clear zeroes file_pieces");
    ASSERT_TEST(brd.a1h8_pieces == 0ULL, "octopus_board_clear zeroes a1h8_pieces");
    ASSERT_TEST(brd.a8h1_pieces == 0ULL, "octopus_board_clear zeroes a8h1_pieces");
    ASSERT_TEST(brd.all_attacks_white == 0ULL, "octopus_board_clear zeroes all_attacks_white");
    ASSERT_TEST(brd.all_attacks_black == 0ULL, "octopus_board_clear zeroes all_attacks_black");
    ASSERT_TEST(brd.pinned_pieces == 0ULL, "octopus_board_clear zeroes pinned_pieces");
    ASSERT_TEST(brd.zobrist == 0ULL, "octopus_board_clear zeroes zobrist");
}

static void test_board_set_piece(void) {
    printf("\n--- Test Suite 2: Piece Placement & Removal ---\n");

    board_t brd;
    octopus_board_clear(&brd);

    /* Place White King on E1 */
    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    ASSERT_TEST(brd.king_white == (1ULL << SQ_E1), "octopus_board_set_piece sets white king on E1");
    ASSERT_TEST((brd.all_pieces_white & (1ULL << SQ_E1)) != 0ULL, "octopus_board_set_piece updates all_pieces_white for E1");
    ASSERT_TEST((brd.all_pieces & (1ULL << SQ_E1)) != 0ULL, "octopus_board_set_piece updates all_pieces for E1");

    /* Place Black King on E8 */
    octopus_board_set_piece(&brd, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);
    ASSERT_TEST(brd.king_black == (1ULL << SQ_E8), "octopus_board_set_piece sets black king on E8");
    ASSERT_TEST((brd.all_pieces_black & (1ULL << SQ_E8)) != 0ULL, "octopus_board_set_piece updates all_pieces_black for E8");

    /* Replace piece on E1 with White Queen */
    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_QUEEN, COLOR_WHITE);
    ASSERT_TEST(brd.king_white == 0ULL, "octopus_board_set_piece clears former king from E1 when overwritten");
    ASSERT_TEST(brd.queens_white == (1ULL << SQ_E1), "octopus_board_set_piece sets queen on E1");

    /* Remove piece from E1 using PIECE_TYPE_NONE */
    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_NONE, COLOR_NONE);
    ASSERT_TEST(brd.queens_white == 0ULL, "octopus_board_set_piece removes queen on E1");
    ASSERT_TEST((brd.all_pieces_white & (1ULL << SQ_E1)) == 0ULL, "octopus_board_set_piece clears all_pieces_white bit on E1");
}

static void test_board_attacks_and_pins(void) {
    printf("\n--- Test Suite 3: Attack Aggregation & Pin Ray Computation ---\n");

    board_t brd;
    octopus_board_clear(&brd);

    /* Setup position:
     * White: King E1, Rook E2, Pawn E4, Knight F3
     * Black: King E8, Rook E7, Bishop G4
     */
    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_E2, PIECE_TYPE_ROOK, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_E4, PIECE_TYPE_PAWN, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_F3, PIECE_TYPE_KNIGHT, COLOR_WHITE);

    octopus_board_set_piece(&brd, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);
    octopus_board_set_piece(&brd, SQ_E7, PIECE_TYPE_ROOK, COLOR_BLACK);
    octopus_board_set_piece(&brd, SQ_G4, PIECE_TYPE_BISHOP, COLOR_BLACK);

    /* 1. Attack Aggregation checks */
    ASSERT_TEST(brd.pawns_attacks_white == ((1ULL << SQ_D5) | (1ULL << SQ_F5)), "Pawn attacks generated on D5 and F5");
    ASSERT_TEST((brd.all_attacks_white & (1ULL << SQ_D5)) != 0ULL, "D5 included in all_attacks_white");
    ASSERT_TEST((brd.all_attacks_white & (1ULL << SQ_E3)) != 0ULL, "E3 included in all_attacks_white (Rook ray)");
    ASSERT_TEST((brd.all_attacks_white & (1ULL << SQ_G5)) != 0ULL, "G5 included in all_attacks_white (Knight leap)");

    /* 2. Pin detection checks: Black Rook E8 pins White Rook E2 to White King E1 */
    board_t pin_brd;
    octopus_board_clear(&pin_brd);
    octopus_board_set_piece(&pin_brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&pin_brd, SQ_C8, PIECE_TYPE_KING, COLOR_BLACK);
    octopus_board_set_piece(&pin_brd, SQ_E2, PIECE_TYPE_ROOK, COLOR_WHITE);
    octopus_board_set_piece(&pin_brd, SQ_E8, PIECE_TYPE_ROOK, COLOR_BLACK);

    ASSERT_TEST((pin_brd.pinned_pieces & (1ULL << SQ_E2)) != 0ULL, "Rook on E2 is pinned to King on E1 by Black Rook E8");
    ASSERT_TEST(pin_brd.pin_ray[SQ_E2] != 0ULL, "Pin ray for E2 is correctly populated");
}

static void test_board_check_positive_and_fault_injection(void) {
    printf("\n--- Test Suite 4: Structural Validation & Fault Injection ---\n");

    board_t brd;
    octopus_board_clear(&brd);

    /* 1. Set valid minimal two-king position */
    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);
    ASSERT_TEST(octopus_board_check(&brd) == true, "octopus_board_check validates pristine two-king position");

    /* 2. Add full array of pieces */
    octopus_board_set_piece(&brd, SQ_E2, PIECE_TYPE_PAWN, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_G1, PIECE_TYPE_KNIGHT, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_C1, PIECE_TYPE_BISHOP, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_A1, PIECE_TYPE_ROOK, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_D1, PIECE_TYPE_QUEEN, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_E7, PIECE_TYPE_PAWN, COLOR_BLACK);
    octopus_board_set_piece(&brd, SQ_B8, PIECE_TYPE_KNIGHT, COLOR_BLACK);
    ASSERT_TEST(octopus_board_check(&brd) == true, "octopus_board_check validates multi-piece board state");

    /* 3. Fault Injection: Color occupancy desync */
    board_t fault1 = brd;
    fault1.all_pieces_white ^= (1ULL << SQ_H3);
    ASSERT_TEST(octopus_board_check(&fault1) == false, "octopus_board_check catches color occupancy bit desync");

    /* 4. Fault Injection: Overlapping piece bitboards */
    board_t fault2 = brd;
    fault2.pawns_white |= (1ULL << SQ_G1);
    ASSERT_TEST(octopus_board_check(&fault2) == false, "octopus_board_check catches piece bitboard overlap");

    /* 5. Fault Injection: Rotated line-slicing desync */
    board_t fault3 = brd;
    fault3.file_pieces ^= (1ULL << 10);
    ASSERT_TEST(octopus_board_check(&fault3) == false, "octopus_board_check catches rotated line-slicing desync");

    /* 6. Fault Injection: Missing White King */
    board_t fault4 = brd;
    fault4.king_white = 0ULL;
    fault4.all_pieces_white &= ~(1ULL << SQ_E1);
    fault4.all_pieces &= ~(1ULL << SQ_E1);
    ASSERT_TEST(octopus_board_check(&fault4) == false, "octopus_board_check catches missing white king");

    /* 7. Fault Injection: Corrupted attack mask */
    board_t fault5 = brd;
    fault5.all_attacks_white ^= (1ULL << SQ_D5);
    ASSERT_TEST(octopus_board_check(&fault5) == false, "octopus_board_check catches corrupted attack mask desync");

    /* 8. Fault Injection: Corrupted pin ray mask */
    board_t pin_test_brd;
    octopus_board_clear(&pin_test_brd);
    octopus_board_set_piece(&pin_test_brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&pin_test_brd, SQ_C8, PIECE_TYPE_KING, COLOR_BLACK);
    octopus_board_set_piece(&pin_test_brd, SQ_E2, PIECE_TYPE_ROOK, COLOR_WHITE);
    octopus_board_set_piece(&pin_test_brd, SQ_E8, PIECE_TYPE_ROOK, COLOR_BLACK);

    board_t fault6 = pin_test_brd;
    fault6.pin_ray[SQ_E2] ^= (1ULL << SQ_E6);
    ASSERT_TEST(octopus_board_check(&fault6) == false, "octopus_board_check catches corrupted pin ray desync");
}

static void test_state_info_init(void) {
    printf("\n--- Test Suite 5: StateInfo Initialization Verification ---\n");

    state_info_t st;
    st.zobrist = 0x123456789ABCDEF0ULL;
    st.halfmove_clock = 42;
    st.game_ply = 10;
    st.castling_rights = 0;
    st.en_passant_sq = SQ_E3;

    octopssp_state_init(&st);

    ASSERT_TEST(st.zobrist == 0ULL, "octopssp_state_init zeroes zobrist key");
    ASSERT_TEST(st.halfmove_clock == 0, "octopssp_state_init zeroes halfmove_clock");
    ASSERT_TEST(st.game_ply == 0, "octopssp_state_init zeroes game_ply");
    ASSERT_TEST(st.en_passant_sq == SQ_NONE, "octopssp_state_init resets en_passant_sq to SQ_NONE");
    ASSERT_TEST(st.checkers == 0ULL, "octopssp_state_init zeroes checkers mask");
    ASSERT_TEST(st.pinned_pieces == 0ULL, "octopssp_state_init zeroes pinned_pieces mask");
    ASSERT_TEST(st.dirty_log.dirty_num == 0, "octopssp_state_init zeroes dirty_log.dirty_num");
    ASSERT_TEST(st.previous == NULL, "octopssp_state_init resets previous pointer to NULL");
}

static void test_chess_parse_fen(void) {
    printf("\n--- Test Suite 6: Pure Piece-Placement FEN Parse Verification ---\n");

    board_t brd;
    state_info_t st;

    /* 1. Standard start position FEN */
    bool ok1 = octopus_set_board_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", &brd, &st);
    ASSERT_TEST(ok1 == true, "octopus_set_board_fen parses standard startpos FEN");
    ASSERT_TEST(octopus_board_check(&brd) == true, "octopus_set_board_fen produces 100% structurally sound board");

    /* 2. Custom FEN string */
    bool ok2 = octopus_set_board_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", &brd, &st);
    ASSERT_TEST(ok2 == true, "octopus_set_board_fen parses KiwiPete position FEN");
    ASSERT_TEST(brd.king_white != 0ULL && brd.king_black != 0ULL, "KiwiPete position contains both kings");

    /* 3. Reject invalid input: NULL string or board */
    ASSERT_TEST(octopus_set_board_fen(NULL, &brd, &st) == false, "octopus_set_board_fen rejects NULL FEN string");
    ASSERT_TEST(octopus_set_board_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR", NULL, &st) == false, "octopus_set_board_fen rejects NULL board pointer");

    /* 4. Reject position missing a king */
    bool ok_nokey = octopus_set_board_fen("8/8/8/8/8/8/8/8", &brd, &st);
    ASSERT_TEST(ok_nokey == false, "octopus_set_board_fen rejects empty position missing kings");
}

static void test_oriented_piece_and_sq(void) {
    printf("\n--- Test Suite 7: Oriented Piece and Square Extraction Verification ---\n");

    board_t brd;
    state_info_t st;
    octopus_set_board_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", &brd, &st);

    square_t out_sq;
    /* White Knight at E5 (SQ_E5 = 36) from White Perspective */
    uint8_t pc_w = octopus_get_oriented_piece_and_sq(&brd, SQ_E5, COLOR_WHITE, &out_sq);
    ASSERT_TEST(pc_w == (uint8_t)PIECE_TYPE_KNIGHT, "White perspective Knight on E5 returns piece index 2");
    ASSERT_TEST(out_sq == SQ_E5, "White perspective Knight on E5 leaves square un-flipped");

    /* White Knight at E5 (SQ_E5 = 36) from Black Perspective */
    uint8_t pc_b = octopus_get_oriented_piece_and_sq(&brd, SQ_E5, COLOR_BLACK, &out_sq);
    ASSERT_TEST(pc_b == (uint8_t)(PIECE_TYPE_KNIGHT + 6), "Black perspective friendly/enemy Knight returns enemy piece index 8");
    ASSERT_TEST(out_sq == (square_t)(SQ_E5 ^ 56), "Black perspective flips square index vertically");

    /* Empty square returns 0 (SQ_E3 is un-occupied in KiwiPete) */
    uint8_t pc_empty = octopus_get_oriented_piece_and_sq(&brd, SQ_E3, COLOR_WHITE, &out_sq);
    ASSERT_TEST(pc_empty == 0, "Empty square returns 0 piece index");
}

static void test_move_to_uci_str(void) {
    printf("\n--- Test Suite 8: Move to UCI String Formatting Verification ---\n");

    char buf[8];

    /* Quiet move e2e4: SQ_E2 (12) -> SQ_E4 (28) */
    uint16_t m1 = PACK_MOVE(SQ_E2, SQ_E4, FLAG_NORMAL);
    octopus_move_to_uci_str(m1, buf);
    ASSERT_TEST(strcmp(buf, "e2e4") == 0, "octopus_move_to_uci_str formats quiet move e2e4");

    /* Promotion move a7a8q: SQ_A7 (48) -> SQ_A8 (56) */
    uint16_t m2 = PACK_MOVE(SQ_A7, SQ_A8, FLAG_PROMOTION_QUEEN);
    octopus_move_to_uci_str(m2, buf);
    ASSERT_TEST(strcmp(buf, "a7a8q") == 0, "octopus_move_to_uci_str formats promotion move a7a8q");

    /* Null move MOVE_NONE */
    octopus_move_to_uci_str(MOVE_NONE, buf);
    ASSERT_TEST(strcmp(buf, "0000") == 0, "octopus_move_to_uci_str formats MOVE_NONE as 0000");
}

int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Kernel: Layer 1 Chess Helpers Test Suite  \n");
    printf("=====================================================\n");

    /* Initialize runtime attack & ray lookup tables */
    octopssp_init_bitboards();

    test_board_clear();
    test_board_set_piece();
    test_board_attacks_and_pins();
    test_board_check_positive_and_fault_injection();
    test_state_info_init();
    test_chess_parse_fen();
    test_oriented_piece_and_sq();
    test_move_to_uci_str();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n",
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
