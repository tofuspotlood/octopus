/* ========================================================================= */
/* tests/test_movegens.c - Layer 4 Unit Tests: Move Generator State Machine */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#if __has_include("chess.h")
#include "chess.h"
#elif __has_include("octopssp/include/chess.h")
#include "octopssp/include/chess.h"
#else
#include "../chess.h"
#endif

#if __has_include("types.h")
#include "types.h"
#elif __has_include("octopssp/include/types.h")
#include "octopssp/include/types.h"
#else
#include "../types.h"
#endif

#if __has_include("bitboards.h")
#include "bitboards.h"
#elif __has_include("octopssp/include/bitboards.h")
#include "octopssp/include/bitboards.h"
#else
#include "../bitboards.h"
#endif

#if __has_include("state_info.h")
#include "state_info.h"
#elif __has_include("octopssp/include/state_info.h")
#include "octopssp/include/state_info.h"
#else
#include "../state_info.h"
#endif

#if __has_include("movegens.h")
#include "movegens.h"
#elif __has_include("octopssp/include/movegens.h")
#include "octopssp/include/movegens.h"
#else
#include "../movegens.h"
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

/* -------------------------------------------------------------------------
 * Test Suite 1: Stage 2 Initialization & Bitmask Verification
 * ------------------------------------------------------------------------- */
static void test_stage2_initialization(void) {
    printf("\n--- Test Suite 1: Stage 2 Initialization ---\n");

    board_t brd;
    setup_startpos(&brd);
    /* Set promotion pawn on Rank 7, castling rights active, and en-passant target */
    brd.pawns_white |= (1ULL << SQ_A7);
    brd.generator_bitfield = 0ULL;
    state_info_t st;
    octopssp_state_init(&st);
    st.castling_rights = 0x0F;
    st.en_passant_sq = SQ_E6;

    move_picker_t picker;
    memset(&picker, 0, sizeof(picker));
    octopssp_prep_stage2_movegens(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(picker.stage == 2, "octopssp_prep_stage2_movegens sets stage to 2");
    ASSERT_TEST(picker.generator_bitfield == STAGE2_TACTICAL_MASK, "octopssp_prep_stage2_movegens activates Stage 2 tactical bitmask (Indices 0..37)");
}

/* -------------------------------------------------------------------------
 * Test Suite 2: Stage 3 Initialization & Bitmask Verification
 * ------------------------------------------------------------------------- */
static void test_stage3_initialization(void) {
    printf("\n--- Test Suite 2: Stage 3 Initialization ---\n");

    board_t brd;
    setup_startpos(&brd);
    brd.generator_bitfield = 0ULL;
    state_info_t st;
    octopssp_state_init(&st);

    move_picker_t picker;
    memset(&picker, 0, sizeof(picker));
    octopssp_prep_stage3_movegens(&picker, &brd, &st, MOVE_NONE);

    ASSERT_TEST(picker.stage == 3, "octopssp_prep_stage3_movegens sets stage to 3");
    ASSERT_TEST(picker.generator_bitfield == STAGE3_QUIET_MASK, "octopssp_prep_stage3_movegens activates Stage 3 quiet bitmask (Indices 38..63)");

    /* Verify double pawn push pruning when pawns exist off start rank */
    setup_startpos(&brd);
    brd.pawns_white = (1ULL << SQ_E3); /* Pawns exist, but none on Rank 2 */
    brd.generator_bitfield = 0ULL;
    memset(&picker, 0, sizeof(picker));
    octopssp_prep_stage3_movegens(&picker, &brd, &st, MOVE_NONE);
    ASSERT_TEST(picker.generator_bitfield == (STAGE3_QUIET_MASK & ~DOUBLE_PAWN_PUSH_MASK), "octopssp_prep_stage3_movegens prunes double pawn push bits when no start rank pawns exist");

    /* Verify piece-presence pruning when Knights are absent */
    setup_startpos(&brd);
    brd.knights_white = 0ULL;
    brd.generator_bitfield = 0ULL;
    memset(&picker, 0, sizeof(picker));
    octopssp_prep_stage3_movegens(&picker, &brd, &st, MOVE_NONE);
    ASSERT_TEST((picker.generator_bitfield & STAGE3_KNIGHTS_MASK) == 0ULL, "octopssp_prep_stage3_movegens prunes knight generators when no friendly knights exist");
}

/* -------------------------------------------------------------------------
 * Test Suite 3: Bitfield Exclusion Masking (Already Executed Sub-Generators)
 * ------------------------------------------------------------------------- */
static void test_bitfield_exclusion_masking(void) {
    printf("\n--- Test Suite 3: Bitfield Exclusion Masking ---\n");

    board_t brd;
    setup_startpos(&brd);
    brd.pawns_white |= (1ULL << SQ_A7);
    brd.generator_bitfield = (1ULL << 5) | (1ULL << 45); /* Mask out generators 5 and 45 */
    state_info_t st;
    octopssp_state_init(&st);
    st.castling_rights = 0x0F;
    st.en_passant_sq = SQ_E6;

    move_picker_t picker_s2;
    memset(&picker_s2, 0, sizeof(picker_s2));
    octopssp_prep_stage2_movegens(&picker_s2, &brd, &st, MOVE_NONE);
    ASSERT_TEST((picker_s2.generator_bitfield & (1ULL << 5)) == 0ULL, "Stage 2 masks out already-executed generator bit 5");

    move_picker_t picker_s3;
    memset(&picker_s3, 0, sizeof(picker_s3));
    octopssp_prep_stage3_movegens(&picker_s3, &brd, &st, MOVE_NONE);
    ASSERT_TEST((picker_s3.generator_bitfield & (1ULL << 45)) == 0ULL, "Stage 3 masks out already-executed generator bit 45");
}

/* -------------------------------------------------------------------------
 * Test Suite 4: Stage Mask Isolation (Tactical vs Quiet)
 * ------------------------------------------------------------------------- */
static void test_stage_mask_isolation(void) {
    printf("\n--- Test Suite 4: Stage Mask Isolation ---\n");

    board_t brd;
    setup_startpos(&brd);
    brd.generator_bitfield = 0ULL;
    state_info_t st;
    octopssp_state_init(&st);

    move_picker_t picker_tactic;
    memset(&picker_tactic, 0, sizeof(picker_tactic));
    octopssp_prep_stage2_movegens(&picker_tactic, &brd, &st, MOVE_NONE);

    ASSERT_TEST((picker_tactic.generator_bitfield & STAGE3_QUIET_MASK) == 0ULL, "Stage 2 bitfield has 0 overlap with STAGE3_QUIET_MASK");
    ASSERT_TEST((picker_tactic.generator_bitfield & ~STAGE2_TACTICAL_MASK) == 0ULL, "Stage 2 bitfield contains strictly tactical generators (0..37)");

    move_picker_t picker_quiet;
    memset(&picker_quiet, 0, sizeof(picker_quiet));
    octopssp_prep_stage3_movegens(&picker_quiet, &brd, &st, MOVE_NONE);

    ASSERT_TEST((picker_quiet.generator_bitfield & STAGE2_TACTICAL_MASK) == 0ULL, "Stage 3 bitfield has 0 overlap with STAGE2_TACTICAL_MASK");
    ASSERT_TEST((picker_quiet.generator_bitfield & ~STAGE3_QUIET_MASK) == 0ULL, "Stage 3 bitfield contains strictly quiet generators (38..63)");
}

/* -------------------------------------------------------------------------
 * Test Suite 5: Stage 1 Hash Move (tt_move) Deduplication
 * ------------------------------------------------------------------------- */
static void test_tt_move_deduplication(void) {
    printf("\n--- Test Suite 5: TT Move Deduplication ---\n");

    move_picker_t picker;
    memset(&picker, 0, sizeof(picker));
    board_t brd;
    octopus_board_clear(&brd);
    state_info_t st;
    octopssp_state_init(&st);

    uint16_t hash_move = PACK_MOVE(SQ_E2, SQ_E4, FLAG_NORMAL);

    /* Set up picker where destination cursor has SQ_E4 and SQ_E5, and tt_move == SQ_E2->SQ_E4 */
    picker.stage = 2;
    picker.generator_bitfield = 0ULL;
    picker.froms = 0ULL;
    picker.current_from_sq = SQ_E2;
    picker.current_flags = FLAG_NORMAL;
    picker.tos = (1ULL << SQ_E4) | (1ULL << SQ_E5);
    picker.tt_move = hash_move;

    /* Next move call should skip SQ_E2->SQ_E4 (since it matches tt_move) and return SQ_E2->SQ_E5 directly */
    uint16_t move = octopssp_get_next_move_white(&picker, &brd, &st);
    ASSERT_TEST(move != hash_move, "octopssp_get_next_move_white deduplicates Stage 1 TT move candidate");
    ASSERT_TEST(UNPACK_MOVE_TO(move) == SQ_E5, "octopssp_get_next_move_white skips TT move and returns next destination SQ_E5");
}

/* -------------------------------------------------------------------------
 * Test Suite 6: Dual-Color Entry Points & Independent Iteration
 * ------------------------------------------------------------------------- */
static void test_dual_color_entry_points(void) {
    printf("\n--- Test Suite 6: Dual-Color Entry Points & Independent Iteration ---\n");

    board_t brd;
    octopus_board_clear(&brd);
    state_info_t st;
    octopssp_state_init(&st);

    move_picker_t picker_w, picker_b;
    memset(&picker_w, 0, sizeof(picker_w));
    memset(&picker_b, 0, sizeof(picker_b));

    picker_w.stage = 2;
    picker_w.generator_bitfield = 0ULL;
    picker_w.froms = 0ULL;
    picker_w.current_from_sq = SQ_E2;
    picker_w.current_flags = FLAG_NORMAL;
    picker_w.tos = (1ULL << SQ_E4);

    picker_b.stage = 2;
    picker_b.generator_bitfield = 0ULL;
    picker_b.froms = 0ULL;
    picker_b.current_from_sq = SQ_E7;
    picker_b.current_flags = FLAG_NORMAL;
    picker_b.tos = (1ULL << SQ_E5);

    uint16_t move_w = octopssp_get_next_move_white(&picker_w, &brd, &st);
    uint16_t move_b = octopssp_get_next_move_black(&picker_b, &brd, &st);

    ASSERT_TEST(UNPACK_MOVE_FROM(move_w) == SQ_E2 && UNPACK_MOVE_TO(move_w) == SQ_E4, "octopssp_get_next_move_white yields White candidate E2-E4");
    ASSERT_TEST(UNPACK_MOVE_FROM(move_b) == SQ_E7 && UNPACK_MOVE_TO(move_b) == SQ_E5, "octopssp_get_next_move_black yields Black candidate E7-E5");

    uint16_t move_w_exhaust = octopssp_get_next_move_white(&picker_w, &brd, &st);
    uint16_t move_b_exhaust = octopssp_get_next_move_black(&picker_b, &brd, &st);

    ASSERT_TEST(move_w_exhaust == MOVE_NONE, "White picker exhausts independently");
    ASSERT_TEST(move_b_exhaust == MOVE_NONE, "Black picker exhausts independently");
}

/* -------------------------------------------------------------------------
 * Test Suite 7: Startpos Attack Bitboard Boundary Verification
 * ------------------------------------------------------------------------- */
static void test_startpos_attack_bitboards(void) {
    printf("\n--- Test Suite 7: Startpos Attack Bitboard Boundary Verification ---\n");

    board_t brd;
    setup_startpos(&brd);

    bitboard_t rank4_mask = 0x00000000FF000000ULL; /* Rank 4 (A4..H4) */
    bitboard_t rank5_mask = 0x000000FF00000000ULL; /* Rank 5 (A5..H5) */

    bitboard_t white_rank4_attacks = brd.all_attacks_white & rank4_mask;
    bitboard_t black_rank5_attacks = brd.all_attacks_black & rank5_mask;

    if (white_rank4_attacks != 0ULL) {
        printf("  [DEBUG] White Rank 4 attack leak detected: 0x%016llX\n", (unsigned long long)white_rank4_attacks);
        printf("  [DEBUG] pawns_attacks_white   : 0x%016llX\n", (unsigned long long)brd.pawns_attacks_white);
        printf("  [DEBUG] knights_attacks_white : 0x%016llX\n", (unsigned long long)brd.knights_attacks_white);
        printf("  [DEBUG] bishops_attacks_white : 0x%016llX\n", (unsigned long long)brd.bishops_attacks_white);
        printf("  [DEBUG] rooks_attacks_white   : 0x%016llX\n", (unsigned long long)brd.rooks_attacks_white);
        printf("  [DEBUG] queens_attacks_white  : 0x%016llX\n", (unsigned long long)brd.queens_attacks_white);
    }

    if (black_rank5_attacks != 0ULL) {
        printf("  [DEBUG] Black Rank 5 attack leak detected: 0x%016llX\n", (unsigned long long)black_rank5_attacks);
    }

    ASSERT_TEST(white_rank4_attacks == 0ULL, "White all_attacks_white has zero attack bits on Rank 4 in startpos");
    ASSERT_TEST(black_rank5_attacks == 0ULL, "Black all_attacks_black has zero attack bits on Rank 5 in startpos");
}

int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Layer 4: Move Generator State Machine Tests\n");
    printf("=====================================================\n");

    test_stage2_initialization();
    test_stage3_initialization();
    test_bitfield_exclusion_masking();
    test_stage_mask_isolation();
    test_tt_move_deduplication();
    test_dual_color_entry_points();
    test_startpos_attack_bitboards();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n",
           tests_passed, tests_run,
           (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? EXIT_SUCCESS : EXIT_FAILURE;
}
