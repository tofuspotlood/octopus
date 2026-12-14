/* =========================================================================
 * tests/test_movegens.c - MovePicker & Sub-Generator Verification Suite
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>

#include "state_info.h"
#include "movegens.h"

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

/* -------------------------------------------------------------------------
 * Test Suite 1: Move Packing & Unpacking Domain
 * ------------------------------------------------------------------------- */
static void test_move_packing(void) {
    printf("\n--- Test Suite 1: Move Packing Domain Macros ---\n");

    /* Normal Quiet Move */
    uint16_t move_normal = PACK_MOVE(SQ_E2, SQ_E4, FLAG_NORMAL);
    ASSERT_TEST(UNPACK_MOVE_FROM(move_normal) == SQ_E2, "UNPACK_MOVE_FROM restores origin square (SQ_E2)");
    ASSERT_TEST(UNPACK_MOVE_TO(move_normal) == SQ_E4, "UNPACK_MOVE_TO restores target square (SQ_E4)");
    ASSERT_TEST(UNPACK_MOVE_FLAGS(move_normal) == FLAG_NORMAL, "UNPACK_MOVE_FLAGS restores FLAG_NORMAL");

    /* Promotion Move (Queen) */
    uint16_t move_promo = PACK_MOVE(SQ_E7, SQ_E8, FLAG_PROMOTION_QUEEN);
    ASSERT_TEST(UNPACK_MOVE_FROM(move_promo) == SQ_E7, "UNPACK_MOVE_FROM restores origin square (SQ_E7)");
    ASSERT_TEST(UNPACK_MOVE_TO(move_promo) == SQ_E8, "UNPACK_MOVE_TO restores target square (SQ_E8)");
    ASSERT_TEST(UNPACK_MOVE_FLAGS(move_promo) == FLAG_PROMOTION_QUEEN, "UNPACK_MOVE_FLAGS restores FLAG_PROMOTION_QUEEN");

    /* Promotion Move (Knight) */
    uint16_t move_knight_promo = PACK_MOVE(SQ_F7, SQ_F8, FLAG_PROMOTION_KNIGHT);
    ASSERT_TEST(UNPACK_MOVE_FLAGS(move_knight_promo) == FLAG_PROMOTION_KNIGHT, "UNPACK_MOVE_FLAGS restores FLAG_PROMOTION_KNIGHT");

    /* Special Move Flags: En Passant & Castling */
    uint16_t move_ep = PACK_MOVE(SQ_E5, SQ_D6, FLAG_EN_PASSANT);
    ASSERT_TEST(UNPACK_MOVE_FLAGS(move_ep) == FLAG_EN_PASSANT, "UNPACK_MOVE_FLAGS restores FLAG_EN_PASSANT");

    uint16_t move_ks_castle = PACK_MOVE(SQ_E1, SQ_G1, FLAG_CASTLE_SHORT);
    ASSERT_TEST(UNPACK_MOVE_FLAGS(move_ks_castle) == FLAG_CASTLE_SHORT, "UNPACK_MOVE_FLAGS restores FLAG_CASTLE_SHORT");

    uint16_t move_qs_castle = PACK_MOVE(SQ_E8, SQ_C8, FLAG_CASTLE_LONG);
    ASSERT_TEST(UNPACK_MOVE_FLAGS(move_qs_castle) == FLAG_CASTLE_LONG, "UNPACK_MOVE_FLAGS restores FLAG_CASTLE_LONG");

    /* Zero move constant */
    ASSERT_TEST(MOVE_NONE == 0x0000U, "MOVE_NONE is defined as 0x0000U scalar sentinel");
}

/* -------------------------------------------------------------------------
 * Test Suite 2: Color-Agnostic Stage Initializers
 * ------------------------------------------------------------------------- */
static void test_move_picker_initialization(void) {
    printf("\n--- Test Suite 2: Color-Agnostic Stage Initializers ---\n");

    move_picker_t picker;
    board_t brd;
    brd.generator_bitfield = 0ULL;

    /* Stage 2 Tactical Setup */
    octopssp_prep_stage2_movegens(&picker, &brd, 0x1234);
    ASSERT_TEST(picker.stage == 2, "octopssp_prep_stage2_movegens sets stage to 2");
    ASSERT_TEST(picker.froms == 0ULL, "octopssp_prep_stage2_movegens clears origin cursor 'froms'");
    ASSERT_TEST(picker.tos == 0ULL, "octopssp_prep_stage2_movegens clears target cursor 'tos'");
    ASSERT_TEST(picker.current_from_sq == SQ_NONE, "octopssp_prep_stage2_movegens sets current_from_sq to SQ_NONE");
    ASSERT_TEST(picker.tt_move == 0x1234, "octopssp_prep_stage2_movegens retains Stage 1 TT move candidate");
    ASSERT_TEST(picker.generator_bitfield == STAGE2_TACTICAL_MASK, "octopssp_prep_stage2_movegens activates Stage 2 tactical bitmask (Indices 0..40)");

    /* Stage 3 Quiet Setup */
    octopssp_prep_stage3_movegens(&picker, &brd, 0x5678);
    ASSERT_TEST(picker.stage == 3, "octopssp_prep_stage3_movegens sets stage to 3");
    ASSERT_TEST(picker.froms == 0ULL, "octopssp_prep_stage3_movegens clears origin cursor 'froms'");
    ASSERT_TEST(picker.tos == 0ULL, "octopssp_prep_stage3_movegens clears target cursor 'tos'");
    ASSERT_TEST(picker.current_from_sq == SQ_NONE, "octopssp_prep_stage3_movegens sets current_from_sq to SQ_NONE");
    ASSERT_TEST(picker.tt_move == 0x5678, "octopssp_prep_stage3_movegens retains Stage 1 TT move candidate");
    ASSERT_TEST(picker.generator_bitfield == STAGE3_QUIET_MASK, "octopssp_prep_stage3_movegens activates Stage 3 quiet bitmask (Indices 41..62)");

    /* Bitmask filtering test */
    brd.generator_bitfield = (1ULL << 5) | (1ULL << 45); /* Mask out generators 5 and 45 */
    octopssp_prep_stage2_movegens(&picker, &brd, MOVE_NONE);
    ASSERT_TEST((picker.generator_bitfield & (1ULL << 5)) == 0ULL, "Stage 2 masks out already-executed generator bit 5");

    octopssp_prep_stage3_movegens(&picker, &brd, MOVE_NONE);
    ASSERT_TEST((picker.generator_bitfield & (1ULL << 45)) == 0ULL, "Stage 3 masks out already-executed generator bit 45");

    /* NULL Safety check */
    octopssp_prep_stage2_movegens(NULL, &brd, MOVE_NONE);
    octopssp_prep_stage3_movegens(NULL, &brd, MOVE_NONE);
    ASSERT_TEST(true, "Stage initializers gracefully handle NULL picker pointers without crashing");
}

/* -------------------------------------------------------------------------
 * Test Suite 3: get_next_move Destination Popping & Cursor Exhaustion
 * ------------------------------------------------------------------------- */
static void test_get_next_move_destination_popping(void) {
    printf("\n--- Test Suite 3: get_next_move Destination Popping & Cursor Exhaustion ---\n");

    move_picker_t picker;
    board_t brd;
    state_info_t st;
    octopssp_state_init(&st);

    /* Direct cursor state setup: 1 origin square (SQ_E2), 2 destination squares (SQ_E3, SQ_E4) */
    picker.stage = 2;
    picker.generator_bitfield = 0ULL;
    picker.froms = 0ULL;
    picker.current_from_sq = SQ_E2;
    picker.tos = (1ULL << SQ_E3) | (1ULL << SQ_E4);
    picker.tt_move = MOVE_NONE;

    /* First call should pop LSB destination SQ_E3 (bit 20) */
    uint16_t move1 = octopssp_get_next_move_white(&picker, &brd, &st);
    ASSERT_TEST(UNPACK_MOVE_FROM(move1) == SQ_E2, "octopssp_get_next_move_white pops from SQ_E2");
    ASSERT_TEST(UNPACK_MOVE_TO(move1) == SQ_E3, "octopssp_get_next_move_white pops LSB destination SQ_E3 first");
    ASSERT_TEST(picker.tos == (1ULL << SQ_E4), "octopssp_get_next_move_white clears LSB via _blsr_u64 (SQ_E4 remaining)");

    /* Second call should pop destination SQ_E4 (bit 28) */
    uint16_t move2 = octopssp_get_next_move_white(&picker, &brd, &st);
    ASSERT_TEST(UNPACK_MOVE_FROM(move2) == SQ_E2, "octopssp_get_next_move_white pops from SQ_E2");
    ASSERT_TEST(UNPACK_MOVE_TO(move2) == SQ_E4, "octopssp_get_next_move_white pops remaining destination SQ_E4");
    ASSERT_TEST(picker.tos == 0ULL, "octopssp_get_next_move_white drains 'tos' bitboard cursor to 0ULL");

    /* Third call on exhausted cursors returns MOVE_NONE */
    uint16_t move3 = octopssp_get_next_move_white(&picker, &brd, &st);
    ASSERT_TEST(move3 == MOVE_NONE, "octopssp_get_next_move_white returns MOVE_NONE when cursors and generator bitfields drain");
}

/* -------------------------------------------------------------------------
 * Test Suite 4: Stage Mask Isolation (Tactical vs Quiet)
 * ------------------------------------------------------------------------- */
static void test_stage_mask_isolation(void) {
    printf("\n--- Test Suite 4: Stage Mask Isolation ---\n");

    board_t brd;
    brd.generator_bitfield = 0ULL;

    move_picker_t picker_tactic;
    octopssp_prep_stage2_movegens(&picker_tactic, &brd, MOVE_NONE);

    /* Verify no quiet generator bits (41..62) are active in Stage 2 */
    ASSERT_TEST((picker_tactic.generator_bitfield & STAGE3_QUIET_MASK) == 0ULL, "Stage 2 bitfield has 0 overlap with STAGE3_QUIET_MASK");
    ASSERT_TEST((picker_tactic.generator_bitfield & ~STAGE2_TACTICAL_MASK) == 0ULL, "Stage 2 bitfield contains strictly tactical generators (0..40)");

    move_picker_t picker_quiet;
    octopssp_prep_stage3_movegens(&picker_quiet, &brd, MOVE_NONE);

    /* Verify no tactical generator bits (0..40) are active in Stage 3 */
    ASSERT_TEST((picker_quiet.generator_bitfield & STAGE2_TACTICAL_MASK) == 0ULL, "Stage 3 bitfield has 0 overlap with STAGE2_TACTICAL_MASK");
    ASSERT_TEST((picker_quiet.generator_bitfield & ~STAGE3_QUIET_MASK) == 0ULL, "Stage 3 bitfield contains strictly quiet generators (41..62)");
}

/* -------------------------------------------------------------------------
 * Test Suite 5: Stage 1 Hash Move (tt_move) Deduplication
 * ------------------------------------------------------------------------- */
static void test_tt_move_deduplication(void) {
    printf("\n--- Test Suite 5: TT Move Deduplication ---\n");

    move_picker_t picker;
    board_t brd;
    state_info_t st;
    octopssp_state_init(&st);

    uint16_t hash_move = PACK_MOVE(SQ_E2, SQ_E4, FLAG_NORMAL);

    /* Set up picker where destination cursor has SQ_E4 and SQ_E5, and tt_move == SQ_E2->SQ_E4 */
    picker.stage = 2;
    picker.generator_bitfield = 0ULL;
    picker.froms = 0ULL;
    picker.current_from_sq = SQ_E2;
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
    state_info_t st;
    octopssp_state_init(&st);

    move_picker_t picker_w, picker_b;

    /* Setup White Picker */
    picker_w.stage = 2;
    picker_w.generator_bitfield = 0ULL;
    picker_w.froms = 0ULL;
    picker_w.current_from_sq = SQ_E2;
    picker_w.tos = (1ULL << SQ_E4);
    picker_w.tt_move = MOVE_NONE;

    /* Setup Black Picker */
    picker_b.stage = 2;
    picker_b.generator_bitfield = 0ULL;
    picker_b.froms = 0ULL;
    picker_b.current_from_sq = SQ_E7;
    picker_b.tos = (1ULL << SQ_E5);
    picker_b.tt_move = MOVE_NONE;

    uint16_t move_w = octopssp_get_next_move_white(&picker_w, &brd, &st);
    uint16_t move_b = octopssp_get_next_move_black(&picker_b, &brd, &st);

    ASSERT_TEST(UNPACK_MOVE_FROM(move_w) == SQ_E2 && UNPACK_MOVE_TO(move_w) == SQ_E4, "octopssp_get_next_move_white yields White candidate E2-E4");
    ASSERT_TEST(UNPACK_MOVE_FROM(move_b) == SQ_E7 && UNPACK_MOVE_TO(move_b) == SQ_E5, "octopssp_get_next_move_black yields Black candidate E7-E5");

    /* Confirm independent exhaustion */
    ASSERT_TEST(octopssp_get_next_move_white(&picker_w, &brd, &st) == MOVE_NONE, "White picker exhausts independently");
    ASSERT_TEST(octopssp_get_next_move_black(&picker_b, &brd, &st) == MOVE_NONE, "Black picker exhausts independently");
}

int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Kernel: MovePicker & Generator Test Suite \n");
    printf("=====================================================\n");

    test_move_packing();
    test_move_picker_initialization();
    test_get_next_move_destination_popping();
    test_stage_mask_isolation();
    test_tt_move_deduplication();
    test_dual_color_entry_points();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", 
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}

