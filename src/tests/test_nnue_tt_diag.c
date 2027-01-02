/* ========================================================================= */
/* src/tests/test_nnue_tt_diag.c - Diagnostic Test Harness for NNUE & TT    */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) + POSIX.1-2008                                  */
/* ========================================================================= */

#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>

#include "types.h"
#include "chess.h"
#include "bitboards.h"
#include "zobrist.h"
#include "state_info.h"
#include "eval.h"
#include "nnue.h"
#include "search.h"
#include "search_root.h"
#include "uci.h"
#include "uci_options.h"
#include "uci_nnuefile.h"
#include "uci_position.h"
#include "uci_time.h"
#include "tt.h"
#include "qtt.h"
#include "literals.h"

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
/* Test Suite 1: Pure NNUE Evaluation Isolation                            */
/* ------------------------------------------------------------------------- */
static void test_diag_eval_isolation(void) {
    printf("\n--- Diagnostic Suite 1: Pure NNUE Evaluation Isolation ---\n");

    board_t brd;
    state_info_t st;

    /* 1. Startpos evaluation */
    bool ok = octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &brd, &st);
    ASSERT_TEST(ok, "Startpos FEN parsed successfully");

    int16_t eval_start_w = octopssp_eval_position_white(&brd, &st);
    int16_t eval_start_b = octopssp_eval_position_black(&brd, &st);
    printf("  [Diag] Startpos Eval (White POV): %d cp\n", (int)eval_start_w);
    printf("  [Diag] Startpos Eval (Black POV): %d cp\n", (int)eval_start_b);
    ASSERT_TEST(eval_start_w == eval_start_b, "Startpos POV symmetry holds (eval_w == eval_b)");

    /* 2. Position after 1. e2e4 */
    const char* e4_fen = "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1";
    ok = octopus_set_board_fen(e4_fen, &brd, &st);
    ASSERT_TEST(ok, "1. e2e4 FEN parsed successfully");

    int16_t eval_e4_w = octopssp_eval_position_white(&brd, &st);
    int16_t eval_e4_b = octopssp_eval_position_black(&brd, &st);
    printf("  [Diag] Post 1.e4 Eval (White POV): %d cp\n", (int)eval_e4_w);
    printf("  [Diag] Post 1.e4 Eval (Black POV): %d cp\n", (int)eval_e4_b);

    /* 3. Position with material imbalance (Black Queen missing) */
    const char* no_bq_fen = "rnb1kbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1";
    ok = octopus_set_board_fen(no_bq_fen, &brd, &st);
    ASSERT_TEST(ok, "No-Black-Queen FEN parsed successfully");

    int16_t eval_no_bq_w = octopssp_eval_position_white(&brd, &st);
    printf("  [Diag] No-Black-Queen Eval (White POV): %d cp\n", (int)eval_no_bq_w);
    ASSERT_TEST(eval_no_bq_w > eval_e4_w + 400, "NNUE score reflects major material advantage (+400 cp delta)");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 2: Search Driver TT Isolation & Score Verification            */
/* ------------------------------------------------------------------------- */
static void test_diag_search_tt_isolation(void) {
    printf("\n--- Diagnostic Suite 2: Search Driver TT Isolation & Score Verification ---\n");

    board_t brd;
    state_info_t st;
    const char* e4_fen = "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1";
    octopus_set_board_fen(e4_fen, &brd, &st);

    /* Phase A: Normal Search with Transposition Table Active (Extended to Depth 16) */
    printf("\n  [Pass A] Running Root Search with TT Enabled (32 MB) to Depth 16...\n");
    octopssp_tt_clear();
    octopssp_qtt_clear();

    uci_go_params_t params;
    memset(&params, 0, sizeof(params));
    params.depth = 16;

    uci_state_t* uci_st = octopus_uci_get_state();
    uci_st->active_color = COLOR_BLACK;

    uci_time_allocate(&g_time_control, COLOR_BLACK, &params, 10);
    uint16_t best_move_tt = octopssp_search_root(&brd, &st, &params);
    ASSERT_TEST(best_move_tt != MOVE_NONE, "TT-enabled search returns valid move candidate");

    /* Phase B: Search with Clear TT per Iteration (Extended to Depth 16) */
    printf("\n  [Pass B] Running Search with TT Cleared per Iteration to Depth 16...\n");
    search_stack_t ss;
    octopssp_search_stack_init(&ss);

    for (int d = 1; d <= 16; d++) {
        octopssp_tt_clear();
        octopssp_qtt_clear();
        int16_t score = octopssp_mtd_search_black(&brd, &st, &ss, 0, d);
        printf("    [Depth %2d] Score: %6d cp | Nodes: %8llu | QNodes: %8llu | TT Hits: %8llu\n",
               d, (int)score, (unsigned long long)ss.stats.nodes,
               (unsigned long long)ss.stats.qnodes, (unsigned long long)ss.stats.tt_hits);
    }
    ASSERT_TEST(ss.stats.nodes > 0, "TT-cleared search executes valid leaf expansions");
}

/* ------------------------------------------------------------------------- */
/* Main Diagnostic Runner                                                    */
/* ------------------------------------------------------------------------- */
int main(int argc, char** argv) {
    setbuf(stdout, NULL);

    printf("=================================================================\n");
    printf("  Octopus NNUE & Transposition Table Diagnostic Harness          \n");
    printf("=================================================================\n");

    /* Mandatory Subsystem Pre-Flight Setup */
    octopssp_init_bitboards();
    octopus_zobrist_init();
    octopus_uci_init();

    const char* nnue_path = (argc > 1) ? argv[1] : "octopus.nnue";
    bool loaded = octopus_nnuefile_load(nnue_path, false);
    if (loaded) {
        printf("[Init] Successfully loaded NNUE binary weights from: %s\n", nnue_path);
    } else {
        printf("[Init] WARNING: Could not load '%s'. Running with default baseline weights.\n", nnue_path);
    }

    test_diag_eval_isolation();
    test_diag_search_tt_isolation();

    printf("\n=================================================================\n");
    printf("  Diagnostic Results: %d / %d tests passed (%s)\n",
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=================================================================\n");

    return (tests_passed == tests_run) ? EXIT_SUCCESS : EXIT_FAILURE;
}
