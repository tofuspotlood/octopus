/* =========================================================================
 * src/uci/uci_time.h - Layer 7-b: Time Control Management Header
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_UCI_TIME_H
#define OCTOPUS_UCI_TIME_H

#include <stdint.h>
#include <stdbool.h>
#include <stdatomic.h>
#include "types.h"
#include "uci_parser.h"

#ifndef MAX_SEARCH_DEPTH
#define MAX_SEARCH_DEPTH 128
#endif

typedef struct {
    _Atomic int64_t start_time_ms;
    _Atomic int64_t soft_limit_ms;
    _Atomic int64_t hard_limit_ms;
    uint64_t    max_nodes;
    int32_t     max_depth;
    atomic_bool stop_flag;
} time_control_t;

extern time_control_t g_time_control;

/* Initializes time control state to default values */
void uci_time_init(time_control_t* tc);

/* Calculates soft/hard search time limits based on UCI go parameters */
void uci_time_allocate(time_control_t* tc, color_t active_color, const uci_go_params_t* params, int move_overhead_ms);
void uci_time_allocate_ply(time_control_t* tc, color_t active_color, const uci_go_params_t* params, int move_overhead_ms, uint16_t game_ply);

/* Lock-free helper polled by search threads every 2048 nodes */
bool uci_should_stop(time_control_t* tc, uint64_t searched_nodes);

/* Utility to get monotonic wall-clock time in milliseconds */
int64_t uci_time_get_current_ms(void);

#endif /* OCTOPUS_UCI_TIME_H */
