/* =========================================================================
 * src/tests/test_uci_time.c - Layer 7-b: Time Control Unit Test Suite
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "uci_time.h"
#include "uci_parser.h"
#include "types.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <limits.h>
#include <stdbool.h>

static void test_uci_time_init(void) {
    time_control_t tc;
    uci_time_init(&tc);

    assert(tc.start_time_ms == 0);
    assert(tc.soft_limit_ms == 0);
    assert(tc.hard_limit_ms == 0);
    assert(tc.max_nodes == 0);
    assert(tc.max_depth == MAX_SEARCH_DEPTH);
    assert(!atomic_load(&tc.stop_flag));

    printf("[PASS] test_uci_time_init\n");
}

static void test_uci_time_get_current_ms(void) {
    int64_t t1 = uci_time_get_current_ms();
    assert(t1 > 0);
    
    /* Simple loop to ensure non-decreasing monotonic clock */
    for (volatile int i = 0; i < 1000000; i++) {}

    int64_t t2 = uci_time_get_current_ms();
    assert(t2 >= t1);

    printf("[PASS] test_uci_time_get_current_ms\n");
}

static void test_uci_time_parse_params(void) {
    uci_go_params_t params;

    octopus_uci_parse_go_params("wtime 60000 btime 30000 winc 1000 binc 500 movestogo 30 depth 10 nodes 500000", &params);
    assert(params.wtime == 60000);
    assert(params.btime == 30000);
    assert(params.winc == 1000);
    assert(params.binc == 500);
    assert(params.movestogo == 30);
    assert(params.depth == 10);
    assert(params.nodes == 500000);
    assert(!params.infinite);

    octopus_uci_parse_go_params("movetime 2500", &params);
    assert(params.movetime == 2500);

    octopus_uci_parse_go_params("infinite", &params);
    assert(params.infinite);

    octopus_uci_parse_go_params("ponder", &params);
    assert(params.ponder);

    printf("[PASS] test_uci_time_parse_params\n");
}

static void test_uci_time_allocate(void) {
    time_control_t tc;
    uci_go_params_t params;
    int overhead = 10;

    /* Case 1: Infinite search */
    octopus_uci_parse_go_params("infinite", &params);
    uci_time_allocate(&tc, COLOR_WHITE, &params, overhead);
    assert(tc.soft_limit_ms == INT64_MAX);
    assert(tc.hard_limit_ms == INT64_MAX);

    /* Case 2: Fixed movetime */
    octopus_uci_parse_go_params("movetime 1000", &params);
    uci_time_allocate(&tc, COLOR_WHITE, &params, overhead);
    assert(tc.soft_limit_ms == 990);
    assert(tc.hard_limit_ms == 990);

    /* Case 3: Clock allocation White (60000ms left, 40 moves to go default, 1000ms inc) */
    octopus_uci_parse_go_params("wtime 60000 winc 1000", &params);
    uci_time_allocate(&tc, COLOR_WHITE, &params, overhead);
    /* remaining = 60000 - 10 = 59990; base = 59990 / 40 + (1000 * 3 / 4) = 1499 + 750 = 2249 */
    assert(tc.soft_limit_ms == 2249);
    /* hard_cap = 59990 * 8 / 10 = 47992; calc_hard = 2249 * 2 = 4498 */
    assert(tc.hard_limit_ms == 4498);

    /* Case 4: Clock allocation Black with explicit movestogo */
    octopus_uci_parse_go_params("btime 20000 binc 500 movestogo 20", &params);
    uci_time_allocate(&tc, COLOR_BLACK, &params, overhead);
    /* remaining = 20000 - 10 = 19990; base = 19990 / 20 + (500 * 3 / 4) = 999 + 375 = 1374 */
    assert(tc.soft_limit_ms == 1374);
    assert(tc.hard_limit_ms == 2748);

    /* Case 5: Opening dampener at game_ply = 0 (40% scale when movestogo omitted) */
    octopus_uci_parse_go_params("wtime 600000 winc 0", &params);
    uci_time_allocate_ply(&tc, COLOR_WHITE, &params, overhead, 0);
    /* remaining = 599990; base = 599990 / 40 = 14999; 40% = 5999 */
    assert(tc.soft_limit_ms == 5999);
    assert(tc.hard_limit_ms == 11998);

    /* Case 6: Opening dampener at game_ply = 10 (70% scale) */
    uci_time_allocate_ply(&tc, COLOR_WHITE, &params, overhead, 10);
    /* 14999 * 70 / 100 = 10499 */
    assert(tc.soft_limit_ms == 10499);
    assert(tc.hard_limit_ms == 20998);

    /* Case 7: Opening dampener bypassed when explicit movestogo is provided */
    octopus_uci_parse_go_params("btime 20000 binc 500 movestogo 20", &params);
    uci_time_allocate_ply(&tc, COLOR_BLACK, &params, overhead, 0);
    assert(tc.soft_limit_ms == 1374);
    assert(tc.hard_limit_ms == 2748);

    printf("[PASS] test_uci_time_allocate\n");
}

static void test_uci_should_stop(void) {
    time_control_t tc;
    uci_go_params_t params;
    
    /* Max nodes trigger test */
    octopus_uci_parse_go_params("nodes 5000", &params);
    uci_time_allocate(&tc, COLOR_WHITE, &params, 10);
    
    assert(!uci_should_stop(&tc, 1000));
    assert(!uci_should_stop(&tc, 4999));
    assert(uci_should_stop(&tc, 5000));
    assert(atomic_load(&tc.stop_flag));

    /* External stop flag trigger test */
    uci_time_init(&tc);
    assert(!uci_should_stop(&tc, 100));
    atomic_store(&tc.stop_flag, true);
    assert(uci_should_stop(&tc, 100));

    printf("[PASS] test_uci_should_stop\n");
}

int main(void) {
    printf("=====================================================\n");
    printf("  Executing Layer 7-b UCI Time Control Test Suite    \n");
    printf("=====================================================\n");

    test_uci_time_init();
    test_uci_time_get_current_ms();
    test_uci_time_parse_params();
    test_uci_time_allocate();
    test_uci_should_stop();

    printf("=====================================================\n");
    printf("  All Layer 7-b Time Control Tests PASSED!           \n");
    printf("=====================================================\n");

    return 0;
}
