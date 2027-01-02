/* =========================================================================
 * src/tests/test_uci_search.c - Layer 7-b: UCI Search & Root Engine Unit Test Suite
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11) + POSIX.1-2008
 * ========================================================================= */

#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "search_root.h"
#include "search_smp.h"
#include "uci_options.h"
#include "search.h"
#include "uci.h"
#include "uci_time.h"
#include "uci_position.h"
#include "chess.h"
#include "literals.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

static int g_saved_stdout_fd = -1;

static void suppress_stdout(void) {
#ifndef DEBUG
    fflush(stdout);
    g_saved_stdout_fd = dup(STDOUT_FILENO);
    int null_fd = open("/dev/null", O_WRONLY);
    if (null_fd >= 0) {
        dup2(null_fd, STDOUT_FILENO);
        close(null_fd);
    }
#endif
}

static void restore_stdout(void) {
#ifndef DEBUG
    if (g_saved_stdout_fd >= 0) {
        fflush(stdout);
        dup2(g_saved_stdout_fd, STDOUT_FILENO);
        close(g_saved_stdout_fd);
        g_saved_stdout_fd = -1;
    }
#endif
}

static void test_root_search_basic(void) {
    suppress_stdout();
    octopus_uci_init();
    restore_stdout();

    uci_state_t* state = octopus_uci_get_state();
    board_t brd;
    state_info_t st;
    octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &brd, &st);
    assert(octopus_board_check(&brd));

    uci_go_params_t params;
    memset(&params, 0, sizeof(params));
    params.depth = 3;

    uci_time_allocate(&g_time_control, state->active_color, &params, 10);

    suppress_stdout();
    uint16_t best_move = octopssp_search_root(&brd, &st, &params);
    restore_stdout();

    assert(best_move != MOVE_NONE);
    printf("[PASS] test_root_search_basic\n");
}

static void test_root_search_time_limit(void) {
    suppress_stdout();
    octopus_uci_init();
    restore_stdout();

    uci_state_t* state = octopus_uci_get_state();
    board_t brd;
    state_info_t st;
    octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &brd, &st);
    assert(octopus_board_check(&brd));

    uci_go_params_t params;
    memset(&params, 0, sizeof(params));
    params.movetime = 100; /* 100 ms fixed duration */

    uci_time_allocate(&g_time_control, state->active_color, &params, 10);

    suppress_stdout();
    uint16_t best_move = octopssp_search_root(&brd, &st, &params);
    restore_stdout();

    assert(best_move != MOVE_NONE);
    printf("[PASS] test_root_search_time_limit\n");
}

static void test_root_search_async_stop(void) {
    suppress_stdout();
    octopus_uci_init();
    restore_stdout();

    uci_state_t* state = octopus_uci_get_state();
    uci_go_params_t params;
    memset(&params, 0, sizeof(params));
    params.infinite = true;

    uci_time_allocate(&g_time_control, state->active_color, &params, 10);

    suppress_stdout();
    octopssp_search_start_async(&params);

    assert(octopssp_search_is_active());

    usleep(20000); /* 20 ms */

    octopssp_search_stop_async();
    restore_stdout();

    assert(!octopssp_search_is_active());

    printf("[PASS] test_root_search_async_stop\n");
}


static void test_root_search_lazy_smp(void) {
    suppress_stdout();
    octopus_uci_init();
    octopus_uci_cmd_setoption("name Threads value 4");
    restore_stdout();

    uci_state_t* state = octopus_uci_get_state();
    board_t brd;
    state_info_t st;
    octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &brd, &st);
    assert(octopus_board_check(&brd));

    uci_go_params_t params;
    memset(&params, 0, sizeof(params));
    params.depth = 4;

    uci_time_allocate(&g_time_control, state->active_color, &params, 10);

    suppress_stdout();
    uint16_t best_move = octopssp_search_root(&brd, &st, &params);
    octopus_uci_cmd_setoption("name Threads value 1");
    octopssp_smp_shutdown();
    restore_stdout();

    assert(best_move != MOVE_NONE);
    printf("[PASS] test_root_search_lazy_smp\n");
}

static void test_root_search_ponder_and_ponderhit(void) {
    suppress_stdout();
    octopus_uci_init();
    octopus_uci_cmd_setoption("name Threads value 2");
    restore_stdout();

    uci_state_t* state = octopus_uci_get_state();
    uci_go_params_t params;
    memset(&params, 0, sizeof(params));
    params.wtime = 2000;
    params.btime = 2000;
    params.ponder = true;

    uci_time_allocate_ply(&g_time_control, state->active_color, &params, 10, state->current_state.game_ply);

    suppress_stdout();
    octopssp_search_start_async(&params);
    assert(octopssp_search_is_active());

    usleep(20000); /* 20 ms pondering */
    octopssp_search_ponderhit();
    usleep(120000); /* allow live search to run briefly */

    octopssp_search_stop_async();
    octopssp_smp_shutdown();
    restore_stdout();

    assert(!octopssp_search_is_active());
    printf("[PASS] test_root_search_ponder_and_ponderhit\n");
}

int main(void) {
    printf("=====================================================\n");
    printf("  Executing Layer 7-b UCI Root Search Test Suite     \n");
    printf("=====================================================\n");

    test_root_search_basic();
    test_root_search_time_limit();
    test_root_search_async_stop();
    test_root_search_lazy_smp();
    test_root_search_ponder_and_ponderhit();

    printf("=====================================================\n");
    printf("  All Layer 7-b Root Search Tests PASSED!            \n");
    printf("=====================================================\n");

    return 0;
}
