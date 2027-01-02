/* =========================================================================
 * src/octopssp/search_root.c - Layer 7-b: Root Engine & PV Stash Implementation
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#define _POSIX_C_SOURCE 200809L

#include "search_root.h"
#include "search_smp.h"
#include "search.h"
#include "tt.h"
#include "qtt.h"
#include "uci_options.h"
#include "uci_time.h"
#include "uci_position.h"
#include "uci.h"
#include "literals.h"
#include "chess.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>
#include <limits.h>

/* Bounded MTD(f) step-doubling and pass-ceiling parameters (internal NNUE units) */
#define MTD_INIT_STEP  16
#define MTD_MAX_STEP   128
#define MTD_MAX_PASSES 20

static uint16_t g_completed_root_pv[MAX_SEARCH_DEPTH];
static uint8_t  g_completed_root_pv_len = 0;
static pthread_t g_search_thread;
static atomic_bool g_search_active = false;
static atomic_bool g_suppress_bestmove = false;
static uci_go_params_t g_async_go_params;

/* Layer 7 Watchdog Timer State (CLOCK_MONOTONIC) */
static pthread_t g_watchdog_thread;
static atomic_bool g_watchdog_running = false;
static atomic_bool g_watchdog_cancel = false;
static pthread_mutex_t g_watchdog_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_watchdog_cond;
static bool g_watchdog_cond_init = false;
static int64_t g_watchdog_deadline_ms = 0;
static pthread_mutex_t g_watchdog_lifecycle_mutex = PTHREAD_MUTEX_INITIALIZER;

static atomic_bool g_is_pondering = false;
static uci_go_params_t g_ponder_params;
static color_t g_ponder_active_color = COLOR_WHITE;
static uint16_t g_ponder_game_ply = 0;
static pthread_mutex_t g_ponder_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_ponder_cond  = PTHREAD_COND_INITIALIZER;

static int octopssp_tt_hashfull(void) {
    uint8_t cur_gen = (uint8_t)(tt_generation & 0x3FU);
    size_t used = 0;
    size_t total = 0;

    if (tt_white && tt_black && tt_num_buckets > 0) {
        size_t tt_sample = (tt_num_buckets < 250) ? tt_num_buckets : 250;
        total += tt_sample * (size_t)TT_BUCKET_SIZE * 2U;

        for (size_t b = 0; b < tt_sample; b++) {
            for (int s = 0; s < TT_BUCKET_SIZE; s++) {
                uint64_t pw = tt_white[b].slots[s].payload_64;
                if (((pw >> 56) & 0x3ULL) != BOUND_NONE &&
                    ((pw >> 58) & 0x3FULL) == cur_gen) {
                    used++;
                }
                uint64_t pb = tt_black[b].slots[s].payload_64;
                if (((pb >> 56) & 0x3ULL) != BOUND_NONE &&
                    ((pb >> 58) & 0x3FULL) == cur_gen) {
                    used++;
                }
            }
        }
    }

    if (qtt_white && qtt_black && qtt_num_buckets > 0) {
        size_t qtt_sample = (qtt_num_buckets < 125) ? qtt_num_buckets : 125;
        total += qtt_sample * (size_t)QTT_BUCKET_SIZE * 2U;

        for (size_t b = 0; b < qtt_sample; b++) {
            for (int s = 0; s < QTT_BUCKET_SIZE; s++) {
                uint64_t qw = qtt_white[b].slots[s].payload_64;
                if (((qw >> 56) & 0x3ULL) != BOUND_NONE &&
                    ((qw >> 58) & 0x3FULL) == cur_gen) {
                    used++;
                }
                uint64_t qb = qtt_black[b].slots[s].payload_64;
                if (((qb >> 56) & 0x3ULL) != BOUND_NONE &&
                    ((qb >> 58) & 0x3FULL) == cur_gen) {
                    used++;
                }
            }
        }
    }

    if (total == 0) {
        return 0;
    }
    return (int)((used * 1000ULL) / total);
}

static int uci_normalize_cp(int16_t internal_score) {
    return ((int32_t)internal_score * 100) / 360;
}

static void* watchdog_thread_func(void* arg) {
    (void)arg;
    struct timespec ts;
    ts.tv_sec  = (time_t)(g_watchdog_deadline_ms / 1000);
    ts.tv_nsec = (long)((g_watchdog_deadline_ms % 1000) * 1000000L);

    pthread_mutex_lock(&g_watchdog_mutex);
    int rc = 0;
    while (!atomic_load(&g_watchdog_cancel) && rc != ETIMEDOUT) {
        rc = pthread_cond_timedwait(&g_watchdog_cond, &g_watchdog_mutex, &ts);
    }
    pthread_mutex_unlock(&g_watchdog_mutex);

    if (rc == ETIMEDOUT && !atomic_load(&g_watchdog_cancel)) {
        atomic_store(&g_time_control.stop_flag, true);
        atomic_store_explicit(&g_octopssp_stop_search, true, memory_order_relaxed);
    }
    return NULL;
}

static void watchdog_start(void) {
    pthread_mutex_lock(&g_watchdog_lifecycle_mutex);
    if (g_time_control.hard_limit_ms == INT64_MAX || atomic_load(&g_watchdog_running)) {
        pthread_mutex_unlock(&g_watchdog_lifecycle_mutex);
        return;
    }

    if (!g_watchdog_cond_init) {
        pthread_condattr_t attr;
        pthread_condattr_init(&attr);
        pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
        pthread_cond_init(&g_watchdog_cond, &attr);
        pthread_condattr_destroy(&attr);
        g_watchdog_cond_init = true;
    }

    g_watchdog_deadline_ms = g_time_control.start_time_ms + g_time_control.hard_limit_ms;
    atomic_store(&g_watchdog_cancel, false);
    atomic_store(&g_watchdog_running, true);

    if (pthread_create(&g_watchdog_thread, NULL, watchdog_thread_func, NULL) != 0) {
        atomic_store(&g_watchdog_running, false);
    }
    pthread_mutex_unlock(&g_watchdog_lifecycle_mutex);
}

static void watchdog_stop(void) {
    pthread_mutex_lock(&g_watchdog_lifecycle_mutex);
    if (!atomic_load(&g_watchdog_running)) {
        pthread_mutex_unlock(&g_watchdog_lifecycle_mutex);
        return;
    }

    pthread_mutex_lock(&g_watchdog_mutex);
    atomic_store(&g_watchdog_cancel, true);
    pthread_cond_signal(&g_watchdog_cond);
    pthread_mutex_unlock(&g_watchdog_mutex);

    pthread_join(g_watchdog_thread, NULL);
    atomic_store(&g_watchdog_running, false);
    pthread_mutex_unlock(&g_watchdog_lifecycle_mutex);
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

static void format_pv_str(const uint16_t* pv, uint8_t pv_len, char* pv_buf, size_t pv_buf_size) {
    if (!pv_buf || pv_buf_size == 0) return;
    pv_buf[0] = '\0';
    if (!pv || pv_len == 0) return;

    char move_buf[8] = {0};
    size_t offset = 0;
    for (int i = 0; i < pv_len; i++) {
        move_to_uci_str(pv[i], move_buf);
        size_t len = strlen(move_buf);
        if (offset + len + 2 < pv_buf_size) {
            if (i > 0) {
                pv_buf[offset++] = ' ';
            }
            strcpy(&pv_buf[offset], move_buf);
            offset += len;
        }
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
    uint16_t last_info_pv[3] = { MOVE_NONE, MOVE_NONE, MOVE_NONE };
    uint8_t  last_info_pv_len = 0;

    /* Determine side to move: prefer explicit active_color from UCI gateway if available */
    color_t active_color = COLOR_WHITE;
    uci_state_t* state = octopus_uci_get_state();
    if (state) {
        active_color = state->active_color;
    } else {
        active_color = (st->game_ply % 2 == 1) ? COLOR_BLACK : COLOR_WHITE;
    }

    if (params && params->ponder) {
        g_ponder_params = *params;
        g_ponder_active_color = active_color;
        g_ponder_game_ply = st->game_ply;
        atomic_store(&g_is_pondering, true);
    } else {
        atomic_store(&g_is_pondering, false);
    }

    uci_options_t* opts = octopus_uci_get_options();
    uint32_t num_threads = (opts && opts->num_threads > 0U) ? opts->num_threads : 1U;

    if (!atomic_load(&g_time_control.stop_flag)) {
        atomic_store_explicit(&g_octopssp_stop_search, false, memory_order_relaxed);
    }

    tt_generation++;
    watchdog_start();
    octopssp_smp_start_helpers(brd, st, active_color, max_target_depth, gamma, num_threads);

    for (int depth = 1; depth <= max_target_depth; depth++) {
        int64_t iter_start_ms = uci_time_get_current_ms();
        if (uci_should_stop(&g_time_control, octopssp_smp_get_total_nodes(&ss)) ||
            atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
            break;
        }

        int16_t upper_bound = SCORE_INFINITE;
        int16_t lower_bound = -SCORE_INFINITE;
        int16_t g = gamma;
        int32_t step = MTD_INIT_STEP;
        int last_dir = 0;
        int passes = 0;
        uint16_t last_fail_high_pv[MAX_SEARCH_DEPTH];
        uint8_t  last_fail_high_pv_len = 0;

        while (lower_bound < upper_bound && passes < MTD_MAX_PASSES) {
            int16_t beta;
            if (passes == 0) {
                beta = (g == lower_bound) ? (int16_t)(g + 1) : g;
            } else if (lower_bound > -SCORE_INFINITE && upper_bound < SCORE_INFINITE) {
                /* Phase 2: Both bounds established -> bisect strictly inside [lower_bound + 1, upper_bound] */
                int32_t mid = (int32_t)lower_bound + ((int32_t)upper_bound - (int32_t)lower_bound + 1) / 2;
                beta = (int16_t)mid;
            } else if (lower_bound > -SCORE_INFINITE) {
                /* Phase 1a: Failed high (upper_bound still +inf) -> bounded outward step-doubling */
                if (g >= SCORE_MATE - MAX_SEARCH_DEPTH) {
                    beta = (int16_t)(g + 1);
                } else {
                    if (last_dir == 1) {
                        step = (step * 2 < MTD_MAX_STEP) ? (step * 2) : MTD_MAX_STEP;
                    } else {
                        step = MTD_INIT_STEP;
                        last_dir = 1;
                    }
                    int32_t next_beta = (int32_t)g + step;
                    if (next_beta >= SCORE_INFINITE) next_beta = SCORE_INFINITE - 1;
                    if (next_beta <= (int32_t)lower_bound) next_beta = (int32_t)lower_bound + 1;
                    beta = (int16_t)next_beta;
                }
            } else {
                /* Phase 1b: Failed low (lower_bound still -inf) -> bounded outward step-doubling */
                if (g <= -SCORE_MATE + MAX_SEARCH_DEPTH) {
                    beta = g;
                } else {
                    if (last_dir == -1) {
                        step = (step * 2 < MTD_MAX_STEP) ? (step * 2) : MTD_MAX_STEP;
                    } else {
                        step = MTD_INIT_STEP;
                        last_dir = -1;
                    }
                    int32_t next_beta = (int32_t)g - step;
                    if (next_beta <= -SCORE_INFINITE) next_beta = -SCORE_INFINITE + 1;
                    if (next_beta > (int32_t)upper_bound) next_beta = (int32_t)upper_bound;
                    beta = (int16_t)next_beta;
                }
            }

            int16_t score = (active_color == COLOR_WHITE)
                ? octopssp_mtd_search_white(brd, st, &ss, beta, depth)
                : octopssp_mtd_search_black(brd, st, &ss, beta, depth);
            passes++;

            if (atomic_load(&g_time_control.stop_flag) ||
                atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
                break;
            }

            bool is_lowerbound = (score >= beta);
            if (is_lowerbound) {
                lower_bound = score;
                if (ss.pv_length[0] > 0) {
                    last_fail_high_pv_len = ss.pv_length[0];
                    memcpy(last_fail_high_pv, ss.pv_table[0], last_fail_high_pv_len * sizeof(uint16_t));
                }
            } else {
                upper_bound = score;
            }
            g = score;

            if (uci_should_stop(&g_time_control, octopssp_smp_get_total_nodes(&ss))) break;

            /* Emit intermediate bound update if not yet converged and top-3 PV moves changed */
            if (lower_bound < upper_bound && passes < MTD_MAX_PASSES &&
                ss.pv_length[0] > 0 && !atomic_load(&g_suppress_bestmove)) {
                uint64_t pass_nodes = octopssp_smp_get_total_nodes(&ss);
                if (pass_nodes > 125000ULL) {
                    uint8_t cur_len = ss.pv_length[0];
                    bool pv_changed = false;
                    if (last_info_pv_len == 0 || (cur_len > last_info_pv_len && last_info_pv_len < 3)) {
                        pv_changed = true;
                    } else {
                        uint8_t cmp_len = (cur_len < 3) ? cur_len : 3;
                        for (uint8_t i = 0; i < cmp_len; i++) {
                            if (ss.pv_table[0][i] != last_info_pv[i]) {
                                pv_changed = true;
                                break;
                            }
                        }
                    }

                    if (pv_changed) {
                        int64_t pass_elapsed_ms = uci_time_get_current_ms() - g_time_control.start_time_ms;
                        if (pass_elapsed_ms <= 0) pass_elapsed_ms = 1;
                        uint64_t pass_nps = (pass_nodes * 1000ULL) / (uint64_t)pass_elapsed_ms;

                        char pv_buf[1024];
                        format_pv_str(ss.pv_table[0], cur_len, pv_buf, sizeof(pv_buf));

                        int cp_score = uci_normalize_cp(score);
                        str_id_t bound_str = is_lowerbound ? STR_UCI_INFO_LOWERBOUND_LINE : STR_UCI_INFO_UPPERBOUND_LINE;
                        literals_print_str_fmt(bound_str, depth, octopssp_smp_get_max_seldepth(&ss), cp_score,
                                               (unsigned long long)pass_nodes, (unsigned long long)pass_nps,
                                               octopssp_tt_hashfull(), (long long)pass_elapsed_ms, pv_buf);

                        uint8_t save_len = (cur_len < 3) ? cur_len : 3;
                        for (uint8_t i = 0; i < save_len; i++) {
                            last_info_pv[i] = ss.pv_table[0][i];
                        }
                        last_info_pv_len = save_len;
                    }
                }
            }
        }

        if (atomic_load(&g_time_control.stop_flag) ||
            atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
            break;
        }

        if (lower_bound < upper_bound &&
            lower_bound > -SCORE_INFINITE &&
            upper_bound < SCORE_INFINITE) {
            g = (int16_t)((int32_t)lower_bound + ((int32_t)upper_bound - (int32_t)lower_bound) / 2);
        }

        gamma = g;

        /* Checkpoint completed PV (prefer last fail-high PV over truncated fail-low PV) */
        if (last_fail_high_pv_len > 0) {
            g_completed_root_pv_len = last_fail_high_pv_len;
            memcpy(g_completed_root_pv, last_fail_high_pv, g_completed_root_pv_len * sizeof(uint16_t));
        } else {
            g_completed_root_pv_len = ss.pv_length[0];
            if (g_completed_root_pv_len > 0) {
                memcpy(g_completed_root_pv, ss.pv_table[0], g_completed_root_pv_len * sizeof(uint16_t));
            }
        }

        int64_t elapsed_ms = uci_time_get_current_ms() - g_time_control.start_time_ms;
        if (elapsed_ms <= 0) elapsed_ms = 1;
        uint64_t total_nodes = octopssp_smp_get_total_nodes(&ss);

        /* Formulate UCI info stream (skip noisy updates <= 125,000 nodes) */
        if (total_nodes > 125000ULL && !atomic_load(&g_suppress_bestmove)) {
            uint64_t nps = (total_nodes * 1000ULL) / (uint64_t)elapsed_ms;

            char pv_buf[1024];
            format_pv_str(g_completed_root_pv, g_completed_root_pv_len, pv_buf, sizeof(pv_buf));

            int cp_score = uci_normalize_cp(gamma);
            literals_print_str_fmt(STR_UCI_INFO_LINE, depth, octopssp_smp_get_max_seldepth(&ss), cp_score, (unsigned long long)total_nodes, (unsigned long long)nps, octopssp_tt_hashfull(), (long long)elapsed_ms, pv_buf);

            if (g_completed_root_pv_len > 0) {
                uint8_t save_len = (g_completed_root_pv_len < 3) ? g_completed_root_pv_len : 3;
                for (uint8_t i = 0; i < save_len; i++) {
                    last_info_pv[i] = g_completed_root_pv[i];
                }
                last_info_pv_len = save_len;
            }
        }

        int64_t iter_elapsed_ms = uci_time_get_current_ms() - iter_start_ms;
        if (iter_elapsed_ms < 0) iter_elapsed_ms = 0;

        /* Soft time limit & predictive next-depth termination check */
        if (g_time_control.soft_limit_ms != INT64_MAX) {
            if (elapsed_ms >= g_time_control.soft_limit_ms ||
                elapsed_ms + (iter_elapsed_ms * 3 / 2) > g_time_control.soft_limit_ms) {
                break;
            }
        }
    }

    /* In UCI ponder mode, do not emit bestmove until 'ponderhit' or 'stop' */
    if (atomic_load(&g_is_pondering)) {
        pthread_mutex_lock(&g_ponder_mutex);
        while (atomic_load(&g_is_pondering) &&
               !atomic_load(&g_time_control.stop_flag) &&
               !atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
            pthread_cond_wait(&g_ponder_cond, &g_ponder_mutex);
        }
        pthread_mutex_unlock(&g_ponder_mutex);
    }

    watchdog_stop();
    atomic_store(&g_is_pondering, false);
    atomic_store_explicit(&g_octopssp_stop_search, true, memory_order_relaxed);
    octopssp_smp_wait_helpers();

    return (g_completed_root_pv_len > 0) ? g_completed_root_pv[0] : MOVE_NONE;
}

static void* search_worker_thread_func(void* arg) {
    (void)arg;
    uci_state_t* state = octopus_uci_get_state();

    uint16_t best_move = octopssp_search_root(&state->current_board, &state->current_state, &g_async_go_params);

    if (!atomic_load(&g_suppress_bestmove)) {
        char move_buf[8] = {0};
        move_to_uci_str(best_move, move_buf);
        literals_print_str_fmt(STR_UCI_BESTMOVE, move_buf);
    }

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

    atomic_store(&g_suppress_bestmove, false);
    atomic_store_explicit(&g_octopssp_stop_search, false, memory_order_relaxed);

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
    atomic_store_explicit(&g_octopssp_stop_search, true, memory_order_relaxed);

    pthread_mutex_lock(&g_ponder_mutex);
    atomic_store(&g_is_pondering, false);
    pthread_cond_broadcast(&g_ponder_cond);
    pthread_mutex_unlock(&g_ponder_mutex);

    pthread_join(g_search_thread, NULL);
    atomic_store(&g_search_active, false);
}

void octopssp_search_ponderhit(void) {
    if (!atomic_load(&g_search_active) || !atomic_load(&g_is_pondering)) {
        return;
    }

    uci_options_t* opts = octopus_uci_get_options();
    int move_overhead = opts ? (int)opts->move_overhead : 10;

    uci_go_params_t live_params = g_ponder_params;
    live_params.ponder = false;

    uci_time_allocate_ply(&g_time_control, g_ponder_active_color, &live_params, move_overhead, g_ponder_game_ply);
    watchdog_start();

    pthread_mutex_lock(&g_ponder_mutex);
    atomic_store(&g_is_pondering, false);
    pthread_cond_broadcast(&g_ponder_cond);
    pthread_mutex_unlock(&g_ponder_mutex);
}

void octopssp_search_quit_async(void) {
    atomic_store(&g_suppress_bestmove, true);
    octopssp_search_stop_async();
}

bool octopssp_search_is_active(void) {
    return atomic_load(&g_search_active);
}
