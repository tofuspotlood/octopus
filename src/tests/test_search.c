/* ========================================================================= */
/* src/tests/test_search.c - OctoPSSP Layer 6 Search Kernel Test Suite       */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                   */
/* ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>

#include "search.h"
#include "eval.h"
#include "moves.h"
#include "movegens.h"
#include "tt.h"
#include "qtt.h"
#include "zobrist.h"
#include "bitboards.h"
#include "chess.h"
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

static void setup_test_board(board_t* brd, state_info_t* st) {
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

    octopssp_state_init(st);
    st->castling_rights = 0x0F;
    st->zobrist = 0x123456789ABCDEF0ULL;
}

static void test_draw_detection(void) {
    printf("\n--- Test Suite 1: Draw Detection Kernel (50-move & Repetition) ---\n");

    board_t brd;
    state_info_t st;
    setup_test_board(&brd, &st);

    st.halfmove_clock = 100;
    ASSERT_TEST(octopssp_is_draw(&brd, &st, 1) == true,
                "octopssp_is_draw detects 50-move rule threshold (>= 100 half-moves)");

    st.halfmove_clock = 0;
    ASSERT_TEST(octopssp_is_draw(&brd, &st, 1) == false,
                "octopssp_is_draw permits normal position without 50-move clock");

    state_info_t st_prev1, st_prev2;
    octopssp_state_init(&st_prev1);
    octopssp_state_init(&st_prev2);
    st_prev2.zobrist = st.zobrist;
    st_prev1.previous = &st_prev2;
    st.previous = &st_prev1;
    st.halfmove_clock = 4;
    ASSERT_TEST(octopssp_is_draw(&brd, &st, 2) == true,
                "octopssp_is_draw detects 2-fold repetition along search stack");
}

static void test_white_search_driver(void) {
    printf("\n--- Test Suite 2: White MTD Zero-Window Search Driver ---\n");

    board_t brd;
    state_info_t st;
    setup_test_board(&brd, &st);

    search_stack_t ss;
    octopssp_search_stack_init(&ss);

    int16_t score_white = octopssp_mtd_search_white(&brd, &st, &ss, 0, 2);
    (void)score_white;

    ASSERT_TEST(ss.pv_length[0] > 0,
                "octopssp_mtd_search_white populates root PV line length");
    ASSERT_TEST(ss.pv_table[0][0] != MOVE_NONE,
                "octopssp_mtd_search_white returns valid non-NONE root move");
    ASSERT_TEST(ss.stats.nodes > 0,
                "octopssp_mtd_search_white tracks normal (d>0) legal nodes");
    ASSERT_TEST(ss.stats.qnodes > 0,
                "octopssp_mtd_search_white tracks quiescent (d<=0) legal nodes");
    ASSERT_TEST(ss.stats.nnue_evals > 0,
                "octopssp_mtd_search_white tracks NNUE leaf evaluations");
    ASSERT_TEST(ss.stats.tt_hits <= ss.stats.nodes,
                "Mainline TT hits do not exceed visited normal nodes invariant");
    ASSERT_TEST(ss.stats.stage1_cutoffs + ss.stats.stage2_cutoffs + ss.stats.stage3_cutoffs <= ss.stats.nodes,
                "Total stage cutoffs do not exceed visited normal nodes invariant");
}

static void test_black_search_driver(void) {
    printf("\n--- Test Suite 3: Black MTD Zero-Window Search Driver ---\n");

    board_t brd;
    state_info_t st;
    setup_test_board(&brd, &st);

    search_stack_t ss;
    octopssp_search_stack_init(&ss);

    int16_t score_black = octopssp_mtd_search_black(&brd, &st, &ss, 0, 2);
    (void)score_black;

    ASSERT_TEST(ss.pv_length[0] > 0,
                "octopssp_mtd_search_black populates root PV line length");
    ASSERT_TEST(ss.pv_table[0][0] != MOVE_NONE,
                "octopssp_mtd_search_black returns valid non-NONE root move");
    ASSERT_TEST(ss.stats.nodes > 0,
                "octopssp_mtd_search_black tracks normal (d>0) legal nodes");
    ASSERT_TEST(ss.stats.qnodes > 0,
                "octopssp_mtd_search_black tracks quiescent (d<=0) legal nodes");
    ASSERT_TEST(ss.stats.nnue_evals > 0,
                "octopssp_mtd_search_black tracks NNUE leaf evaluations");
    ASSERT_TEST(ss.stats.tt_hits <= ss.stats.nodes,
                "Mainline TT hits do not exceed visited normal nodes invariant");
    ASSERT_TEST(ss.stats.stage1_cutoffs + ss.stats.stage2_cutoffs + ss.stats.stage3_cutoffs <= ss.stats.nodes,
                "Total stage cutoffs do not exceed visited normal nodes invariant");
}

static void test_tt_synchronization(void) {
    printf("\n--- Test Suite 4: Transposition Table Synchronization ---\n");

    board_t brd;
    state_info_t st;
    setup_test_board(&brd, &st);

    search_stack_t ss;
    octopssp_search_stack_init(&ss);
    octopssp_mtd_search_white(&brd, &st, &ss, 0, 2);

    uint16_t tt_move = MOVE_NONE;
    int16_t tt_score = 0;
    int16_t tt_eval = 0;
    int8_t tt_depth = 0;
    uint8_t tt_bound = 0;

    bool hit = octopssp_tt_probe_white(st.zobrist, &tt_move, &tt_score, &tt_eval, &tt_depth, &tt_bound, tt_generation);

    ASSERT_TEST(hit == true,
                "octopssp_tt_probe_white finds hash entry stored during search pass");
    ASSERT_TEST(tt_move != MOVE_NONE,
                "octopssp_tt_probe_white extracts valid non-NONE hash move candidate");
    ASSERT_TEST(ss.stats.tt_hits > 0 || ss.stats.qtt_hits > 0,
                "Transposition table statistics updated cleanly during search");
}

static void test_see_filter(void) {
    printf("\n--- Test Suite 5: Static Exchange Evaluation (SEE) Filter ---\n");

    board_t brd;
    state_info_t st;

    /* 1. Winning PxQ vs QxP (defended by pawn) */
    octopus_set_board_fen("4k3/8/8/3p4/4P3/8/8/3QK3 w - - 0 1", &brd, &st);
    uint16_t pxp_undef = PACK_MOVE(SQ_E4, SQ_D5, FLAG_NORMAL);
    ASSERT_TEST(octopssp_see_ge_white(&brd, pxp_undef, 0) == true,
                "SEE >= 0 passes undefended e4xd5 capture");

    /* 2. Losing QxP (defended by c6 pawn) */
    octopus_set_board_fen("4k3/8/2p5/3p4/8/8/8/3QK3 w - - 0 1", &brd, &st);
    uint16_t qxp_loss = PACK_MOVE(SQ_D1, SQ_D5, FLAG_NORMAL);
    ASSERT_TEST(octopssp_see_ge_white(&brd, qxp_loss, 0) == false,
                "SEE >= 0 rejects losing Qxd5 defended by c6 pawn");

    /* 3. X-ray battery: Qd1 behind Rd2 capturing on d5 defended by c6 pawn & Rd8 */
    octopus_set_board_fen("3rk3/8/2p5/3p4/8/8/3R4/3QK3 w - - 0 1", &brd, &st);
    uint16_t rxp_xray = PACK_MOVE(SQ_D2, SQ_D5, FLAG_NORMAL);
    /* R(500) takes P(100), P(100) takes R(500), Q(900) takes P(100), R(500) takes Q(900): net +200 - 1400 < 0 */
    ASSERT_TEST(octopssp_see_ge_white(&brd, rxp_xray, 0) == false,
                "SEE >= 0 accounts for x-ray defenders/attackers along d-file");

    /* 4. Winning x-ray battery: Rd1 behind Rd2 capturing undefended/under-defended Rd5 */
    octopus_set_board_fen("4k3/8/2p5/3r4/8/8/3R4/3RK3 w - - 0 1", &brd, &st);
    uint16_t rxr_xray = PACK_MOVE(SQ_D2, SQ_D5, FLAG_NORMAL);
    /* R(500) takes R(500), P(100) takes R(500), R(500) takes P(100): net +100 >= 0 */
    ASSERT_TEST(octopssp_see_ge_white(&brd, rxr_xray, 0) == true,
                "SEE >= 0 detects x-ray rook battery winning exchange");

    /* 5. En passant capture */
    octopus_set_board_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", &brd, &st);
    uint16_t ep_cap = PACK_MOVE(SQ_E5, SQ_D6, FLAG_EN_PASSANT);
    ASSERT_TEST(octopssp_see_ge_white(&brd, ep_cap, 0) == true,
                "SEE >= 0 evaluates en passant capture as winning pawn");

    /* 6. Queen promotion capture */
    octopus_set_board_fen("2r1k3/3P4/8/8/8/8/8/4K3 w - - 0 1", &brd, &st);
    uint16_t promo_cap = PACK_MOVE(SQ_D7, SQ_C8, FLAG_PROMOTION_QUEEN);
    ASSERT_TEST(octopssp_see_ge_white(&brd, promo_cap, 0) == true,
                "SEE >= 0 evaluates undefended queen promotion capture positively");
}

int main(void) {
    /* Unbuffer stdout to ensure instant flush of debug output */
    setbuf(stdout, NULL);

    printf("=====================================================\n");
    printf("  Executing OctoPSSP Layer 6 Search Test Suite       \n");
    printf("=====================================================\n");

    /* 1. Subsystem Initializations Across All Layers (Hidden behind DEBUG) */
#if defined(DEBUG)
    printf("[Init] Initializing Layer 2 Bitboards & Hardware Tables...\n");
#endif
    octopssp_init_bitboards();

#if defined(DEBUG)
    printf("[Init] Initializing Layer 2 Zobrist Key Substrate (792 keys)...\n");
#endif
    octopus_zobrist_init();

#if defined(DEBUG)
    printf("[Init] Initializing Layer 3 Transposition Table (16 MB)...\n");
#endif
    octopssp_tt_init(16);
    assert(tt_white != NULL && "tt_white memory allocation failed!");
    assert(tt_black != NULL && "tt_black memory allocation failed!");

#if defined(DEBUG)
    printf("[Init] Initializing Layer 3 Quiescent TT (16 MB)...\n");
#endif
    octopssp_qtt_init(16);
    assert(qtt_white != NULL && "qtt_white memory allocation failed!");
    assert(qtt_black != NULL && "qtt_black memory allocation failed!");

#if defined(DEBUG)
    printf("[Init] Initializing Layer 5 NNUE Evaluation Pipeline...\n");
#endif
    octopssp_eval_init();

#if defined(DEBUG)
    printf("[Init] All engine layer initializations completed successfully.\n\n");
#endif

    /* 2. Execute Test Suites */
    test_draw_detection();
    test_white_search_driver();
    test_black_search_driver();
    test_tt_synchronization();
    test_see_filter();

    /* 3. Cleanup Allocation Pools */
    octopssp_tt_free();
    octopssp_qtt_free();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", tests_passed, tests_run,
           (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
