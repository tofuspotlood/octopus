/* =========================================================================
 * src/octopssp/include/search_smp.h - Layer 7-b2: Lazy SMP Worker Pool Header
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSSP_SEARCH_SMP_H
#define OCTOPSSP_SEARCH_SMP_H

#include <stdint.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <stdalign.h>
#include <pthread.h>
#include "types.h"
#include "state_info.h"
#include "search.h"

#define OCTOPUS_MAX_THREADS 128

/* Cache-line isolated Lazy SMP helper worker state */
typedef struct {
    alignas(64) pthread_t thread;
    uint32_t       thread_id;
    board_t        brd;
    state_info_t   st;
    search_stack_t ss;
    color_t        active_color;
    int            max_depth;
    int16_t        initial_gamma;
    atomic_uint_fast64_t published_nodes;
    atomic_int     published_seldepth;
    bool           active;
} smp_worker_t;

/* Initializes or resizes the persistent Lazy SMP helper thread pool */
void octopssp_smp_init(uint32_t num_threads);

/* Cleanly terminates and joins all persistent Lazy SMP helper threads */
void octopssp_smp_shutdown(void);

/* Wakes helper threads for a new root search using depth & gamma staggering */
void octopssp_smp_start_helpers(const board_t* brd,
                                const state_info_t* st,
                                color_t active_color,
                                int max_depth,
                                int16_t initial_gamma,
                                uint32_t num_threads);

/* Blocks until all active helper threads have exited the current search */
void octopssp_smp_wait_helpers(void);

/* Aggregates total nodes (mainline + qnodes) across main thread and helpers */
uint64_t octopssp_smp_get_total_nodes(const search_stack_t* main_ss);

/* Returns maximum selective depth reached across main thread and helpers */
int octopssp_smp_get_max_seldepth(const search_stack_t* main_ss);

#endif /* OCTOPSSP_SEARCH_SMP_H */
