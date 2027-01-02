/* =========================================================================
 * src/octopssp/search_smp.c - Layer 7-b2: Lazy SMP Persistent Worker Pool
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#define _POSIX_C_SOURCE 200809L

#include "search_smp.h"
#include "search.h"
#include <string.h>

#define SMP_MTD_INIT_STEP  16
#define SMP_MTD_MAX_STEP   128
#define SMP_MTD_MAX_PASSES 20

static smp_worker_t    g_workers[OCTOPUS_MAX_THREADS - 1];
static pthread_mutex_t g_smp_mutex     = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_smp_wake_cond = PTHREAD_COND_INITIALIZER;
static pthread_cond_t  g_smp_done_cond = PTHREAD_COND_INITIALIZER;

static uint32_t g_pool_size      = 0;
static uint32_t g_active_helpers = 0;
static uint64_t g_search_gen     = 0;
static bool     g_pool_shutdown  = false;

static void smp_run_helper_search(smp_worker_t* w, uint32_t pool_size) {
    static const int16_t gamma_offsets[4] = { 4, -4, 8, -8 };

    uint32_t tid = w->thread_id;
    int depth_offset = (pool_size <= 3U)
        ? (int)(tid & 1U)
        : ((tid % 3U == 0U) ? 2 : (int)(tid & 1U));

    int start_depth = 1 + depth_offset;
    if (start_depth > w->max_depth) {
        start_depth = w->max_depth;
    }

    int16_t gamma = (int16_t)(w->initial_gamma + gamma_offsets[(tid - 1U) & 3U]);

    for (int depth = start_depth; depth <= w->max_depth; depth++) {
        if (atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
            break;
        }

        int16_t upper_bound = SCORE_INFINITE;
        int16_t lower_bound = -SCORE_INFINITE;
        int16_t g = gamma;
        int32_t step = SMP_MTD_INIT_STEP;
        int last_dir = 0;
        int passes = 0;

        while (lower_bound < upper_bound && passes < SMP_MTD_MAX_PASSES) {
            if (atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
                break;
            }

            int16_t beta;
            if (passes == 0) {
                beta = (g == lower_bound) ? (int16_t)(g + 1) : g;
            } else if (lower_bound > -SCORE_INFINITE && upper_bound < SCORE_INFINITE) {
                int32_t mid = (int32_t)lower_bound + ((int32_t)upper_bound - (int32_t)lower_bound + 1) / 2;
                beta = (int16_t)mid;
            } else if (lower_bound > -SCORE_INFINITE) {
                if (g >= SCORE_MATE - MAX_SEARCH_DEPTH) {
                    beta = (int16_t)(g + 1);
                } else {
                    if (last_dir == 1) {
                        step = (step * 2 < SMP_MTD_MAX_STEP) ? (step * 2) : SMP_MTD_MAX_STEP;
                    } else {
                        step = SMP_MTD_INIT_STEP;
                        last_dir = 1;
                    }
                    int32_t next_beta = (int32_t)g + step;
                    if (next_beta >= SCORE_INFINITE) next_beta = SCORE_INFINITE - 1;
                    if (next_beta <= (int32_t)lower_bound) next_beta = (int32_t)lower_bound + 1;
                    beta = (int16_t)next_beta;
                }
            } else {
                if (g <= -SCORE_MATE + MAX_SEARCH_DEPTH) {
                    beta = g;
                } else {
                    if (last_dir == -1) {
                        step = (step * 2 < SMP_MTD_MAX_STEP) ? (step * 2) : SMP_MTD_MAX_STEP;
                    } else {
                        step = SMP_MTD_INIT_STEP;
                        last_dir = -1;
                    }
                    int32_t next_beta = (int32_t)g - step;
                    if (next_beta <= -SCORE_INFINITE) next_beta = -SCORE_INFINITE + 1;
                    if (next_beta > (int32_t)upper_bound) next_beta = (int32_t)upper_bound;
                    beta = (int16_t)next_beta;
                }
            }

            int16_t score = (w->active_color == COLOR_WHITE)
                ? octopssp_mtd_search_white(&w->brd, &w->st, &w->ss, beta, depth)
                : octopssp_mtd_search_black(&w->brd, &w->st, &w->ss, beta, depth);
            passes++;

            atomic_store_explicit(&w->published_nodes,
                                  w->ss.stats.nodes + w->ss.stats.qnodes,
                                  memory_order_relaxed);
            atomic_store_explicit(&w->published_seldepth,
                                  w->ss.stats.seldepth,
                                  memory_order_relaxed);

            if (atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
                break;
            }

            if (score >= beta) {
                lower_bound = score;
            } else {
                upper_bound = score;
            }
            g = score;
        }

        if (atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
            break;
        }

        if (lower_bound < upper_bound &&
            lower_bound > -SCORE_INFINITE &&
            upper_bound < SCORE_INFINITE) {
            g = (int16_t)((int32_t)lower_bound + ((int32_t)upper_bound - (int32_t)lower_bound) / 2);
        }
        gamma = g;
    }
}

static void* smp_worker_thread_func(void* arg) {
    smp_worker_t* w = (smp_worker_t*)arg;
    uint64_t seen_gen = 0;

    for (;;) {
        pthread_mutex_lock(&g_smp_mutex);
        while (!g_pool_shutdown && (g_search_gen == seen_gen || !w->active)) {
            pthread_cond_wait(&g_smp_wake_cond, &g_smp_mutex);
        }
        if (g_pool_shutdown) {
            pthread_mutex_unlock(&g_smp_mutex);
            break;
        }
        seen_gen = g_search_gen;
        uint32_t pool_size = g_pool_size;
        pthread_mutex_unlock(&g_smp_mutex);

        smp_run_helper_search(w, pool_size);

        pthread_mutex_lock(&g_smp_mutex);
        w->active = false;
        if (g_active_helpers > 0) {
            g_active_helpers--;
        }
        if (g_active_helpers == 0) {
            pthread_cond_signal(&g_smp_done_cond);
        }
        pthread_mutex_unlock(&g_smp_mutex);
    }

    return NULL;
}

void octopssp_smp_shutdown(void) {
    pthread_mutex_lock(&g_smp_mutex);
    if (g_pool_size == 0) {
        pthread_mutex_unlock(&g_smp_mutex);
        return;
    }
    while (g_active_helpers > 0) {
        pthread_cond_wait(&g_smp_done_cond, &g_smp_mutex);
    }
    g_pool_shutdown = true;
    uint32_t count = g_pool_size;
    pthread_cond_broadcast(&g_smp_wake_cond);
    pthread_mutex_unlock(&g_smp_mutex);

    for (uint32_t i = 0; i < count; i++) {
        pthread_join(g_workers[i].thread, NULL);
    }

    pthread_mutex_lock(&g_smp_mutex);
    g_pool_size = 0;
    g_pool_shutdown = false;
    pthread_mutex_unlock(&g_smp_mutex);
}

void octopssp_smp_init(uint32_t num_threads) {
    if (num_threads < 1U) num_threads = 1U;
    if (num_threads > OCTOPUS_MAX_THREADS) num_threads = OCTOPUS_MAX_THREADS;
    uint32_t desired = num_threads - 1U;

    pthread_mutex_lock(&g_smp_mutex);
    if (desired == g_pool_size) {
        pthread_mutex_unlock(&g_smp_mutex);
        return;
    }
    pthread_mutex_unlock(&g_smp_mutex);

    octopssp_smp_shutdown();

    if (desired == 0U) {
        return;
    }

    pthread_mutex_lock(&g_smp_mutex);
    g_pool_shutdown = false;
    uint32_t created = 0;
    for (uint32_t i = 0; i < desired; i++) {
        memset(&g_workers[i], 0, sizeof(smp_worker_t));
        g_workers[i].thread_id = i + 1U;
        g_workers[i].active = false;
        atomic_init(&g_workers[i].published_nodes, 0ULL);
        atomic_init(&g_workers[i].published_seldepth, 0);
        if (pthread_create(&g_workers[i].thread, NULL, smp_worker_thread_func, &g_workers[i]) != 0) {
            break;
        }
        created++;
    }
    g_pool_size = created;
    pthread_mutex_unlock(&g_smp_mutex);
}

void octopssp_smp_start_helpers(const board_t* brd,
                                const state_info_t* st,
                                color_t active_color,
                                int max_depth,
                                int16_t initial_gamma,
                                uint32_t num_threads) {
    if (!brd || !st) return;

    octopssp_smp_init(num_threads);

    pthread_mutex_lock(&g_smp_mutex);
    if (g_pool_size == 0U) {
        pthread_mutex_unlock(&g_smp_mutex);
        return;
    }
    while (g_active_helpers > 0) {
        pthread_cond_wait(&g_smp_done_cond, &g_smp_mutex);
    }

    for (uint32_t i = 0; i < g_pool_size; i++) {
        smp_worker_t* w = &g_workers[i];
        w->brd = *brd;
        w->st  = *st;
        octopssp_search_stack_init(&w->ss);
        w->active_color  = active_color;
        w->max_depth     = max_depth;
        w->initial_gamma = initial_gamma;
        atomic_store_explicit(&w->published_nodes, 0ULL, memory_order_relaxed);
        atomic_store_explicit(&w->published_seldepth, 0, memory_order_relaxed);
        w->active = true;
    }

    g_active_helpers = g_pool_size;
    g_search_gen++;
    pthread_cond_broadcast(&g_smp_wake_cond);
    pthread_mutex_unlock(&g_smp_mutex);
}

void octopssp_smp_wait_helpers(void) {
    pthread_mutex_lock(&g_smp_mutex);
    while (g_active_helpers > 0) {
        pthread_cond_wait(&g_smp_done_cond, &g_smp_mutex);
    }
    pthread_mutex_unlock(&g_smp_mutex);
}

uint64_t octopssp_smp_get_total_nodes(const search_stack_t* main_ss) {
    uint64_t total = main_ss ? (main_ss->stats.nodes + main_ss->stats.qnodes) : 0ULL;
    uint32_t pool_size = g_pool_size;
    for (uint32_t i = 0; i < pool_size; i++) {
        total += atomic_load_explicit(&g_workers[i].published_nodes, memory_order_relaxed);
    }
    return total;
}

int octopssp_smp_get_max_seldepth(const search_stack_t* main_ss) {
    int max_sd = main_ss ? main_ss->stats.seldepth : 0;
    uint32_t pool_size = g_pool_size;
    for (uint32_t i = 0; i < pool_size; i++) {
        int h_sd = atomic_load_explicit(&g_workers[i].published_seldepth, memory_order_relaxed);
        if (h_sd > max_sd) {
            max_sd = h_sd;
        }
    }
    return max_sd;
}
