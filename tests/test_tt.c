/* =========================================================================
 * tests/test_tt.c - Transposition Table Unit & Concurrency Test Suite
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <pthread.h>

#include "tt.h"
#include "qtt.h"

#define TEST_PASS 0
#define TEST_FAIL 1

static int total_tests = 0;
static int passed_tests = 0;

#define RUN_TEST(test_func) do { \
    total_tests++; \
    printf("[%s] Running...", #test_func); \
    if (test_func() == TEST_PASS) { \
        passed_tests++; \
        printf("\r[PASS] %s\n", #test_func); \
    } else { \
        printf("\r[FAIL] %s\n", #test_func); \
    } \
} while(0)

/* -------------------------------------------------------------------------
 * Test Suite 1: Memory Layout, Alignment & Bucket Masking
 * ------------------------------------------------------------------------- */
static int test_memory_layout_and_alignment(void) {
    if (sizeof(tt_entry_t) != 16) return TEST_FAIL;
    if (sizeof(tt_bucket_t) != 64) return TEST_FAIL;
    if (sizeof(qtt_entry_t) != 16) return TEST_FAIL;
    if (sizeof(qtt_bucket_t) != 64) return TEST_FAIL;

    /* Initialize 16 MB tables */
    octopssp_tt_init(16);
    octopssp_qtt_init(16);

    if (tt_white == NULL || tt_black == NULL) return TEST_FAIL;
    if (qtt_white == NULL || qtt_black == NULL) return TEST_FAIL;

    /* Verify 64-byte Cache Line Alignment */
    if (((uintptr_t)tt_white % 64) != 0) return TEST_FAIL;
    if (((uintptr_t)tt_black % 64) != 0) return TEST_FAIL;
    if (((uintptr_t)qtt_white % 64) != 0) return TEST_FAIL;
    if (((uintptr_t)qtt_black % 64) != 0) return TEST_FAIL;

    /* Verify Power-of-Two Masking */
    if ((tt_num_buckets & (tt_num_buckets - 1)) != 0) return TEST_FAIL;
    if (tt_mask != (tt_num_buckets - 1)) return TEST_FAIL;

    octopssp_tt_free();
    octopssp_qtt_free();
    return TEST_PASS;
}

/* -------------------------------------------------------------------------
 * Test Suite 2: Payload Bit-Packing & Signed Field Roundtrip
 * ------------------------------------------------------------------------- */
static int test_payload_bitpacking_precision(void) {
    uint16_t in_move = 0x3F42;
    int16_t in_score = -15420;
    int16_t in_eval = 2450;
    int8_t in_depth = 24;
    uint8_t in_bound = 2; /* LOWER bound */
    uint8_t in_gen = 42;

    uint64_t payload = octopssp_tt_pack_payload(in_move, in_score, in_eval, in_depth, in_bound, in_gen);

    uint16_t out_move = 0;
    int16_t out_score = 0;
    int16_t out_eval = 0;
    int8_t out_depth = 0;
    uint8_t out_bound = 0;

    octopssp_tt_unpack_payload(payload, &out_move, &out_score, &out_eval, &out_depth, &out_bound);

    if (out_move != in_move) return TEST_FAIL;
    if (out_score != in_score) return TEST_FAIL;
    if (out_eval != in_eval) return TEST_FAIL;
    if (out_depth != in_depth) return TEST_FAIL;
    if (out_bound != in_bound) return TEST_FAIL;

    return TEST_PASS;
}

/* -------------------------------------------------------------------------
 * Test Suite 3: Lockless XOR Verification Checksum & Miss Handling
 * ------------------------------------------------------------------------- */
static int test_lockless_xor_verification(void) {
    octopssp_tt_init(4);

    uint64_t key1 = 0xABCDEF1234567890ULL;
    uint16_t move1 = 0x1234;
    int16_t score1 = 150;
    int16_t eval1 = 140;
    int8_t depth1 = 8;
    uint8_t bound1 = 3; /* EXACT */
    uint8_t gen1 = 1;

    /* 1. Probe unwritten key -> Must fail */
    uint16_t move_out = 0;
    int16_t score_out = 0, eval_out = 0;
    int8_t depth_out = 0;
    uint8_t bound_out = 0;

    if (octopssp_tt_probe_white(key1, &move_out, &score_out, &eval_out, &depth_out, &bound_out, gen1)) {
        octopssp_tt_free();
        return TEST_FAIL;
    }

    /* 2. Write entry & Probe -> Must succeed with exact match */
    octopssp_tt_write_white(key1, move1, score1, eval1, depth1, bound1, gen1);

    if (!octopssp_tt_probe_white(key1, &move_out, &score_out, &eval_out, &depth_out, &bound_out, gen1)) {
        octopssp_tt_free();
        return TEST_FAIL;
    }
    if (score_out != score1 || depth_out != depth1 || move_out != move1) {
        octopssp_tt_free();
        return TEST_FAIL;
    }

    /* 3. Probe with wrong key -> Must fail */
    uint64_t key2 = key1 ^ 0xFFFFFFFF00000000ULL;
    if (octopssp_tt_probe_white(key2, &move_out, &score_out, &eval_out, &depth_out, &bound_out, gen1)) {
        octopssp_tt_free();
        return TEST_FAIL;
    }

    /* 4. Corrupt entry payload manually -> Must fail XOR check */
    size_t idx = key1 & tt_mask;
    tt_white[idx].slots[0].payload_64 ^= 0x1ULL;
    if (octopssp_tt_probe_white(key1, &move_out, &score_out, &eval_out, &depth_out, &bound_out, gen1)) {
        octopssp_tt_free();
        return TEST_FAIL;
    }

    octopssp_tt_free();
    return TEST_PASS;
}

/* -------------------------------------------------------------------------
 * Test Suite 4: Bucket Associativity & Age-Decay Eviction Policy
 * ------------------------------------------------------------------------- */
static int test_bucket_replacement_policy(void) {
    octopssp_tt_init(4);

    uint64_t base_key = 0x1000000020000000ULL;
    uint64_t stride = tt_num_buckets; /* All keys hash to exact same bucket */

    /* Fill 4 slots */
    for (int i = 0; i < 4; i++) {
        uint64_t k = base_key + (i * stride);
        octopssp_tt_write_white(k, (uint16_t)i, 100, 100, (int8_t)(10 + i), 1, 0);
    }

    /* Verify all 4 slots co-exist */
    uint16_t m; int16_t s, e; int8_t d; uint8_t b;
    for (int i = 0; i < 4; i++) {
        uint64_t k = base_key + (i * stride);
        if (!octopssp_tt_probe_white(k, &m, &s, &e, &d, &b, 0)) {
            octopssp_tt_free();
            return TEST_FAIL;
        }
    }

    /* Write 5th entry with high depth -> Should evict slot 0 (lowest depth 10) */
    uint64_t k_new = base_key + (4 * stride);
    octopssp_tt_write_white(k_new, 99, 500, 500, 30, 1, 0);

    /* Slot 0 key (lowest depth 10) should be evicted */
    if (octopssp_tt_probe_white(base_key, &m, &s, &e, &d, &b, 0)) {
        octopssp_tt_free();
        return TEST_FAIL;
    }

    /* 5th key must be present */
    if (!octopssp_tt_probe_white(k_new, &m, &s, &e, &d, &b, 0)) {
        octopssp_tt_free();
        return TEST_FAIL;
    }

    octopssp_tt_free();
    return TEST_PASS;
}

/* -------------------------------------------------------------------------
 * Test Suite 5: Multi-Threaded Lazy SMP Race Condition Stress Test
 * ------------------------------------------------------------------------- */
#define NUM_THREADS 8
#define OPS_PER_THREAD 100000

typedef struct {
    int thread_id;
    uint64_t seed;
} thread_arg_t;

static void* smp_stress_worker(void* arg) {
    thread_arg_t* targ = (thread_arg_t*)arg;
    uint64_t state = targ->seed;

    uint16_t m; int16_t s, e; int8_t d; uint8_t b;

    for (int i = 0; i < OPS_PER_THREAD; i++) {
        /* LCG pseudo-random generator */
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        uint64_t key = state;
        int16_t val = (int16_t)(state & 0x7FFF);

        if ((i % 2) == 0) {
            octopssp_tt_write_white(key, (uint16_t)(key & 0xFFFF), val, val, (int8_t)(val % 32), 1, 0);
            octopssp_tt_write_black(key, (uint16_t)(key & 0xFFFF), val, val, (int8_t)(val % 32), 1, 0);
            octopssp_qtt_write_white(key, (uint16_t)(key & 0xFFFF), val, val, (int8_t)(val % 32), 1, 0);
            octopssp_qtt_write_black(key, (uint16_t)(key & 0xFFFF), val, val, (int8_t)(val % 32), 1, 0);
        } else {
            octopssp_tt_probe_white(key, &m, &s, &e, &d, &b, 0);
            octopssp_tt_probe_black(key, &m, &s, &e, &d, &b, 0);
            octopssp_qtt_probe_white(key, &m, &s, &e, &d, &b, 0);
            octopssp_qtt_probe_black(key, &m, &s, &e, &d, &b, 0);
        }
    }
    return NULL;
}

static int test_lazy_smp_multithreaded_concurrency(void) {
    octopssp_tt_init(16);
    octopssp_qtt_init(16);

    pthread_t threads[NUM_THREADS];
    thread_arg_t targs[NUM_THREADS];

    for (int i = 0; i < NUM_THREADS; i++) {
        targs[i].thread_id = i;
        targs[i].seed = 10703714247ULL + (i * 99991ULL);
        if (pthread_create(&threads[i], NULL, smp_stress_worker, &targs[i]) != 0) {
            octopssp_tt_free();
            octopssp_qtt_free();
            return TEST_FAIL;
        }
    }

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    octopssp_tt_free();
    octopssp_qtt_free();
    return TEST_PASS;
}

/* -------------------------------------------------------------------------
 * Main Harness Execution
 * ------------------------------------------------------------------------- */
int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Kernel: Transposition Table Test Suite    \n");
    printf("=====================================================\n\n");

    RUN_TEST(test_memory_layout_and_alignment);
    RUN_TEST(test_payload_bitpacking_precision);
    RUN_TEST(test_lockless_xor_verification);
    RUN_TEST(test_bucket_replacement_policy);
    RUN_TEST(test_lazy_smp_multithreaded_concurrency);

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (SUCCESS)\n", passed_tests, total_tests);
    printf("=====================================================\n");

    return (passed_tests == total_tests) ? 0 : 1;
}
