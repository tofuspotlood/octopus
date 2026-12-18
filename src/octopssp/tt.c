/* =========================================================================
 * src/octopssp/tt.c - Lockless Color-Partitioned Transposition Table Impl
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#if __has_include("tt-v2.h")
#include "tt-v2.h"
#else
#include "tt.h"
#endif

#include <stdlib.h>
#include <string.h>

tt_bucket_t *tt_white = NULL;
tt_bucket_t *tt_black = NULL;
size_t tt_num_buckets = 0;
uint64_t tt_mask = 0;
uint8_t tt_generation = 0;

void octopssp_tt_init(size_t size_mb) {
    octopssp_tt_free();

    size_t total_bytes = size_mb * 1024 * 1024;
    size_t raw_buckets = total_bytes / sizeof(tt_bucket_t);

    size_t p2_buckets = 1;
    while (p2_buckets * 2 <= raw_buckets) {
        p2_buckets *= 2;
    }

    tt_num_buckets = (p2_buckets > 0) ? p2_buckets : 1;
    tt_mask = tt_num_buckets - 1;

    tt_white = (tt_bucket_t *)aligned_alloc(64, tt_num_buckets * sizeof(tt_bucket_t));
    tt_black = (tt_bucket_t *)aligned_alloc(64, tt_num_buckets * sizeof(tt_bucket_t));

    if (tt_white) memset(tt_white, 0, tt_num_buckets * sizeof(tt_bucket_t));
    if (tt_black) memset(tt_black, 0, tt_num_buckets * sizeof(tt_bucket_t));

    tt_generation = 0;
}

void octopssp_tt_free(void) {
    if (tt_white) free(tt_white);
    if (tt_black) free(tt_black);
    tt_white = NULL;
    tt_black = NULL;
    tt_num_buckets = 0;
    tt_mask = 0;
}

void octopssp_tt_clear(void) {
    if (tt_white) memset(tt_white, 0, tt_num_buckets * sizeof(tt_bucket_t));
    if (tt_black) memset(tt_black, 0, tt_num_buckets * sizeof(tt_bucket_t));
    tt_generation++;
}
