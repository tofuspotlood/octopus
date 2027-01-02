/* =========================================================================
 * src/uci/uci_time.c - Layer 7-b: Time Control Management Subsystem
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#define _POSIX_C_SOURCE 200809L

#include "uci_time.h"
#include "literals.h"
#include "search.h"
#include <time.h>
#include <stdio.h>
#include <limits.h>

time_control_t g_time_control;

int64_t uci_time_get_current_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
}

void uci_time_init(time_control_t* tc) {
    if (!tc) return;
    tc->start_time_ms = 0;
    tc->soft_limit_ms = 0;
    tc->hard_limit_ms = 0;
    tc->max_nodes     = 0;
    tc->max_depth     = MAX_SEARCH_DEPTH;
    atomic_store(&tc->stop_flag, false);
}

void uci_time_allocate(time_control_t* tc, color_t active_color, const uci_go_params_t* params, int move_overhead_ms) {
    uci_time_allocate_ply(tc, active_color, params, move_overhead_ms, 20);
}

void uci_time_allocate_ply(time_control_t* tc, color_t active_color, const uci_go_params_t* params, int move_overhead_ms, uint16_t game_ply) {
    if (!tc) return;
    uci_time_init(tc);
    tc->start_time_ms = uci_time_get_current_ms();

    if (!params) {
        tc->soft_limit_ms = INT64_MAX;
        tc->hard_limit_ms = INT64_MAX;
        return;
    }

    /* 1. Explicit search limits (depth, nodes, infinite, ponder) */
    if (params->infinite || params->ponder) {
        tc->soft_limit_ms = INT64_MAX;
        tc->hard_limit_ms = INT64_MAX;
        return;
    }

    if (params->depth > 0) {
        tc->max_depth = params->depth;
    }
    if (params->nodes > 0) {
        tc->max_nodes = params->nodes;
    }

    if (params->movetime > 0) {
        int64_t target = (params->movetime > move_overhead_ms) ? (params->movetime - move_overhead_ms) : 1;
        tc->soft_limit_ms = target;
        tc->hard_limit_ms = target;
        return;
    }

    /* 2. Clock-based time management (wtime/btime + winc/binc) */
    int64_t time_left = (active_color == COLOR_WHITE) ? params->wtime : params->btime;
    int64_t inc       = (active_color == COLOR_WHITE) ? params->winc  : params->binc;

    if (time_left <= 0) {
        /* No remaining time provided or unbounded search target */
        tc->soft_limit_ms = INT64_MAX;
        tc->hard_limit_ms = INT64_MAX;
        return;
    }

    /* Deduct move overhead buffer */
    time_left = (time_left > move_overhead_ms) ? (time_left - move_overhead_ms) : 1;

    int32_t moves_to_go = (params->movestogo > 0) ? params->movestogo : 40;

    /* Base allocation per move */
    int64_t base_time = (time_left / moves_to_go) + (inc * 3 / 4);

    /* Opening dampener: conserve clock early when movestogo is omitted (ramps 40% -> 100% over plies 0..20) */
    if (params->movestogo <= 0 && game_ply < 20) {
        int64_t scale_pct = 40 + (int64_t)game_ply * 3;
        base_time = (base_time * scale_pct) / 100;
    }
    if (base_time <= 0) base_time = 1;

    /* Soft limit: target depth completion threshold */
    tc->soft_limit_ms = base_time;

    /* Hard limit: maximum threshold before mid-tree abort (capped at 80% remaining time) */
    int64_t hard_cap = time_left * 8 / 10;
    if (hard_cap <= 0) hard_cap = 1;
    int64_t calculated_hard = base_time * 2;
    tc->hard_limit_ms = (calculated_hard < hard_cap) ? calculated_hard : hard_cap;
}

bool uci_should_stop(time_control_t* tc, uint64_t searched_nodes) {
    if (!tc) return true;

    /* Fast check for external stop signal */
    if (atomic_load(&tc->stop_flag)) {
        return true;
    }

    /* Node count limit check */
    if (tc->max_nodes > 0 && searched_nodes >= tc->max_nodes) {
        atomic_store(&tc->stop_flag, true);
        atomic_store_explicit(&g_octopssp_stop_search, true, memory_order_relaxed);
        return true;
    }

    /* Periodic time check every 2048 nodes */
    if ((searched_nodes & 2047) == 0 && tc->hard_limit_ms != INT64_MAX) {
        int64_t elapsed = uci_time_get_current_ms() - tc->start_time_ms;
        if (elapsed >= tc->hard_limit_ms) {
            atomic_store(&tc->stop_flag, true);
            atomic_store_explicit(&g_octopssp_stop_search, true, memory_order_relaxed);
            return true;
        }
    }

    return false;
}
