/* =========================================================================
 * src/octopssp/qtt.c - Quiescent Transposition Table Implementation
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#if __has_include("qtt-v2.h")
#include "qtt-v2.h"
#else
#include "qtt.h"
#endif

#include <stdlib.h>
#include <string.h>

qtt_bucket_t *qtt_white = NULL;
qtt_bucket_t *qtt_black = NULL;
size_t qtt_num_buckets = 0;
uint64_t qtt_mask = 0;
uint8_t qtt_generation = 0;

void octopssp_qtt_init(size_t size_mb) {
    octopssp_qtt_free();

    size_t total_bytes = size_mb * 1024 * 1024;
    size_t raw_buckets = total_bytes / sizeof(qtt_bucket_t);

    size_t p2_buckets = 1;
    while (p2_buckets * 2 <= raw_buckets) {
        p2_buckets *= 2;
    }

    qtt_num_buckets = (p2_buckets > 0) ? p2_buckets : 1;
    qtt_mask = qtt_num_buckets - 1;

    qtt_white = (qtt_bucket_t *)aligned_alloc(64, qtt_num_buckets * sizeof(qtt_bucket_t));
    qtt_black = (qtt_bucket_t *)aligned_alloc(64, qtt_num_buckets * sizeof(qtt_bucket_t));

    if (qtt_white) memset(qtt_white, 0, qtt_num_buckets * sizeof(qtt_bucket_t));
    if (qtt_black) memset(qtt_black, 0, qtt_num_buckets * sizeof(qtt_bucket_t));

    qtt_generation = 0;
}

void octopssp_qtt_free(void) {
    if (qtt_white) free(qtt_white);
    if (qtt_black) free(qtt_black);
    qtt_white = NULL;
    qtt_black = NULL;
    qtt_num_buckets = 0;
    qtt_mask = 0;
}

void octopssp_qtt_clear(void) {
    if (qtt_white) memset(qtt_white, 0, qtt_num_buckets * sizeof(qtt_bucket_t));
    if (qtt_black) memset(qtt_black, 0, qtt_num_buckets * sizeof(qtt_bucket_t));
    qtt_generation++;
}
