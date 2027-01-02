/* =========================================================================
 * src/octopssp/search_root.c - Layer 7-b: Root Engine & PV Stash Implementation
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "search_root.h"
#include "search.h"
#include "uci_time.h"
#include "uci_position.h"
#include "uci.h"
#include "uci_nnuefile.h"
#include "literals.h"
#include "chess.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <pthread.h>

static uint16_t g_completed_root_pv[MAX_SEARCH_DEPTH];
static uint8_t  g_completed_root_pv_len = 0;
static pthread_t g_search_thread;
static atomic_bool g_search_active = false;
static uci_go_params_t g_async_go_params;

/* Normalizes internal NNUE score units to calibrated UCI centipawns */
static inline int uci_normalize_cp(int16_t internal_score) {
    int pawn_val = octopus_nnuefile_get_pawn_value();
    if (pawn_val <= 0) {
        pawn_val = OCTOPUS_DEFAULT_PAWN_VALUE;
    }
    int s = (int)internal_score;
    int half = pawn_val / 2;
    return (s >= 0)
        ? (s * 100 + half) / pawn_val
        : (s * 100 - half) / pawn_val;
}

/* Converts packed 16-bit move_t into standard UCI coordinate notation string (e.g., "e2e4", "a7a8q") */
static void move_to_uci_str(uint16_t move, char* out_str) {
    if (!out_str) return;
    if (move == MOVE_NONE) {
        strcpy(out_str, "0000");
        return;
    }

    uint8_t from_sq = UNPACK_MOVE_FROM(move);
    uint8_t to_sq   = UNPACK_MOVE_TO(move);
    uint8_t flags   = UNPACK_MOVE_FLAGS(move);

    out_str[0] = 'a' + (from_sq & 7);
    out_str[1] = '1' + (from_sq >> 3);
    out_str[2] = 'a' + (to_sq & 7);
    out_str[3] = '1' + (to_sq >> 3);

    if (flags == FLAG_PROMOTION_KNIGHT) {
        out_str[4] = 'n';
        out_str[5] = '\0';
    } else if (flags == FLAG_PROMOTION_BISHOP) {
        out_str[4] = 'b';
        out_str[5] = '\0';
    } else if (flags == FLAG_PROMOTION_ROOK) {
        out_str[4] = 'r';
        out_str[5] = '\0';
    } else if (flags == FLAG_PROMOTION_QUEEN) {
        out_str[4] = 'q';
        out_str[5] = '\0';
    } else {
        out_str[4] = '\0';
    }
}

uint16_t octopssp_search_root(board_t* brd, state_info_t* st, const uci_go_params_t* params) {
    if (!brd || !st) return MOVE_NONE;

    /* Pre-condition invariant check */
    octopus_board_check(brd);

    search_stack_t ss;
    octopssp_search_stack_init(&ss);

    g_completed_root_pv_len = 0;
    g_completed_root_pv[0] = MOVE_NONE;

    int max_target_depth = (params && params->depth > 0) ? params->depth : MAX_SEARCH_DEPTH;
    int16_t gamma = 0;

    /* Determine side to move: prefer explicit active_color from UCI gateway if available */
    color_t active_color = COLOR_WHITE;
    uci_state_t* state = octopus_uci_get_state();
    if (state) {
        active_color = state->active_color;
    } else {
        active_color = (st->game_ply % 2 == 1) ? COLOR_BLACK : COLOR_WHITE;
    }

    for (int depth = 1; depth <= max_target_depth; depth++) {
        if (uci_should_stop(&g_time_control, ss.stats.nodes)) break;

        ss.stats.seldepth = 0;

        int16_t upper_bound = SCORE_INFINITE;
        int16_t lower_bound = -SCORE_INFINITE;
        int16_t g = gamma;

        while (lower_bound < upper_bound) {
            int16_t beta = (g == lower_bound) ? g + 1 : g;
            int16_t score = (active_color == COLOR_WHITE)
                ? octopssp_mtd_search_white(brd, st, &ss, beta, depth)
                : octopssp_mtd_search_black(brd, st, &ss, beta, depth);

            if (atomic_load(&g_time_control.stop_flag)) break;

            if (score < beta) {
                upper_bound = score;
            } else {
                lower_bound = score;
            }
            g = score;

            if (uci_should_stop(&g_time_control, ss.stats.nodes)) break;
        }

        if (atomic_load(&g_time_control.stop_flag)) break;

        gamma = g;

        /* Checkpoint completed PV */
        g_completed_root_pv_len = ss.pv_length[0];
        if (g_completed_root_pv_len > 0) {
            memcpy(g_completed_root_pv, ss.pv_table[0], g_completed_root_pv_len * sizeof(uint16_t));
        }

        /* Formulate UCI info stream */
        int64_t elapsed_ms = uci_time_get_current_ms() - g_time_control.start_time_ms;
        if (elapsed_ms <= 0) elapsed_ms = 1;
        uint64_t total_nodes = ss.stats.nodes + ss.stats.qnodes;
        uint64_t nps = (total_nodes * 1000ULL) / (uint64_t)elapsed_ms;

        char pv_buf[1024] = {0};
        char move_buf[8] = {0};
        size_t offset = 0;
        for (int i = 0; i < g_completed_root_pv_len; i++) {
            move_to_uci_str(g_completed_root_pv[i], move_buf);
            size_t len = strlen(move_buf);
            if (offset + len + 2 < sizeof(pv_buf)) {
                if (i > 0) {
                    pv_buf[offset++] = ' ';
                }
                strcpy(&pv_buf[offset], move_buf);
                offset += len;
            }
        }

        int abs_gamma = (gamma < 0) ? -(int)gamma : (int)gamma;
        if (abs_gamma >= SCORE_MATE - MAX_SEARCH_DEPTH) {
            int plies_to_mate = SCORE_MATE - abs_gamma;
            int moves_to_mate = (plies_to_mate + 1) / 2;
            if (moves_to_mate < 1) {
                moves_to_mate = 1;
            }
            int mate_val = (gamma < 0) ? -moves_to_mate : moves_to_mate;
            literals_print_str_fmt(STR_UCI_INFO_MATE_LINE, depth, ss.stats.seldepth, mate_val, (unsigned long long)total_nodes, (unsigned long long)nps, (long long)elapsed_ms, pv_buf);
        } else {
            int cp_score = uci_normalize_cp(gamma);
            literals_print_str_fmt(STR_UCI_INFO_LINE, depth, ss.stats.seldepth, cp_score, (unsigned long long)total_nodes, (unsigned long long)nps, (long long)elapsed_ms, pv_buf);
        }

        /* Soft time limit termination check */
        if (g_time_control.soft_limit_ms != INT64_MAX && elapsed_ms >= g_time_control.soft_limit_ms) {
            break;
        }
    }

    return (g_completed_root_pv_len > 0) ? g_completed_root_pv[0] : MOVE_NONE;
}

static void* search_worker_thread_func(void* arg) {
    (void)arg;
    uci_state_t* state = octopus_uci_get_state();

    uint16_t best_move = octopssp_search_root(&state->current_board, &state->current_state, &g_async_go_params);

    char move_buf[8] = {0};
    move_to_uci_str(best_move, move_buf);
    literals_print_str_fmt(STR_UCI_BESTMOVE, move_buf);

    state->is_searching = false;
    atomic_store(&g_search_active, false);
    return NULL;
}

void octopssp_search_start_async(const uci_go_params_t* params) {
    if (atomic_load(&g_search_active)) {
        octopssp_search_stop_async();
    }

    if (params) {
        g_async_go_params = *params;
    } else {
        memset(&g_async_go_params, 0, sizeof(g_async_go_params));
    }

    uci_state_t* state = octopus_uci_get_state();
    state->is_searching = true;
    atomic_store(&g_search_active, true);

    int res = pthread_create(&g_search_thread, NULL, search_worker_thread_func, NULL);
    if (res != 0) {
        state->is_searching = false;
        atomic_store(&g_search_active, false);
    }
}

void octopssp_search_stop_async(void) {
    if (!atomic_load(&g_search_active)) return;

    atomic_store(&g_time_control.stop_flag, true);
    pthread_join(g_search_thread, NULL);
    atomic_store(&g_search_active, false);
}

bool octopssp_search_is_active(void) {
    return atomic_load(&g_search_active);
}
