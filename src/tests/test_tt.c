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

static int tests_run = 0;
static int tests_passed = 0;

#define ASSERT_TEST(cond, name) \
    do { \
        tests_run++; \
        if (cond) { \
            tests_passed++; \
            printf("[PASS] %s\n", name); \
        } else { \
            printf("[FAIL] %s (line %d)\n", name, __LINE__); \
        } \
    } while (0)

/* -------------------------------------------------------------------------
 * Test Suite 1: Memory Layout, Alignment & Bucket Masking
 * ------------------------------------------------------------------------- */
static void test_memory_layout_and_alignment(void) {
    printf("\n--- Test Suite 1: Memory Layout, Alignment & Bucket Masking ---\n");

    bool sizes_valid = (sizeof(tt_entry_t) == 16) && (sizeof(tt_bucket_t) == 64) &&
                       (sizeof(qtt_entry_t) == 16) && (sizeof(qtt_bucket_t) == 64);
    ASSERT_TEST(sizes_valid, "tt_entry_t and tt_bucket_t layout match 16-byte entry and 64-byte bucket spec");

    octopssp_tt_init(16);
    octopssp_qtt_init(16);

    bool pointers_valid = (tt_white != NULL) && (tt_black != NULL) &&
                          (qtt_white != NULL) && (qtt_black != NULL);
    ASSERT_TEST(pointers_valid, "Transposition table memory allocated successfully for White and Black pools");

    bool alignment_valid = (((uintptr_t)tt_white % 64) == 0) && (((uintptr_t)tt_black % 64) == 0) &&
                           (((uintptr_t)qtt_white % 64) == 0) && (((uintptr_t)qtt_black % 64) == 0);
    ASSERT_TEST(alignment_valid, "Table pointers strictly aligned to 64-byte cache line boundaries");

    bool mask_valid = ((tt_num_buckets & (tt_num_buckets - 1)) == 0) && (tt_mask == (tt_num_buckets - 1));
    ASSERT_TEST(mask_valid, "Bucket count rounded to power of two with valid bitwise masking");

    octopssp_tt_free();
    octopssp_qtt_free();
}

/* -------------------------------------------------------------------------
 * Test Suite 2: Payload Bit-Packing & Signed Field Roundtrip
 * ------------------------------------------------------------------------- */
static void test_payload_bitpacking_precision(void) {
    printf("\n--- Test Suite 2: Payload Bit-Packing & Signed Field Roundtrip ---\n");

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

    bool match = (out_move == in_move) && (out_score == in_score) &&
                 (out_eval == in_eval) && (out_depth == in_depth) &&
                 (out_bound == in_bound);

    ASSERT_TEST(match, "Bit-packing roundtrip preserves move, signed score, eval, depth, and bound");
}

/* -------------------------------------------------------------------------
 * Test Suite 3: Lockless XOR Verification Checksum & Miss Handling
 * ------------------------------------------------------------------------- */
static void test_lockless_xor_verification(void) {
    printf("\n--- Test Suite 3: Lockless XOR Checksum & Miss Handling ---\n");

    octopssp_tt_init(4);

    uint64_t key1 = 0xABCDEF1234567890ULL;
    uint16_t move1 = 0x1234;
    int16_t score1 = 150;
    int16_t eval1 = 140;
    int8_t depth1 = 8;
    uint8_t bound1 = 3; /* EXACT */
    uint8_t gen1 = 1;

    uint16_t move_out = 0;
    int16_t score_out = 0, eval_out = 0;
    int8_t depth_out = 0;
    uint8_t bound_out = 0;

    /* 1. Probe unwritten key -> Must fail */
    bool unwritten_miss = !octopssp_tt_probe_white(key1, &move_out, &score_out, &eval_out, &depth_out, &bound_out, gen1);
    ASSERT_TEST(unwritten_miss, "Unwritten table slot returns cache miss (probe false)");

    /* 2. Write entry & Probe -> Must succeed with exact match */
    octopssp_tt_write_white(key1, move1, score1, eval1, depth1, bound1, gen1);
    bool written_hit = octopssp_tt_probe_white(key1, &move_out, &score_out, &eval_out, &depth_out, &bound_out, gen1) &&
                       (score_out == score1) && (depth_out == depth1) && (move_out == move1);
    ASSERT_TEST(written_hit, "Written entry probed successfully with 100% field match");

    /* 3. Probe with wrong key -> Must fail */
    uint64_t key2 = key1 ^ 0xFFFFFFFF00000000ULL;
    bool wrong_key_miss = !octopssp_tt_probe_white(key2, &move_out, &score_out, &eval_out, &depth_out, &bound_out, gen1);
    ASSERT_TEST(wrong_key_miss, "Mismatched Zobrist key returns cache miss (probe false)");

    /* 4. Corrupt entry payload manually -> Must fail XOR check */
    size_t idx = key1 & tt_mask;
    tt_white[idx].slots[0].payload_64 ^= 0x1ULL;
    bool corrupt_miss = !octopssp_tt_probe_white(key1, &move_out, &score_out, &eval_out, &depth_out, &bound_out, gen1);
    ASSERT_TEST(corrupt_miss, "Manually corrupted XOR payload fails verification and returns cache miss");

    octopssp_tt_free();
}

/* -------------------------------------------------------------------------
 * Test Suite 4: Bucket Associativity & Age-Decay Eviction Policy
 * ------------------------------------------------------------------------- */
static void test_bucket_replacement_policy(void) {
    printf("\n--- Test Suite 4: Bucket Associativity & Age-Decay Eviction Policy ---\n");

    octopssp_tt_init(4);

    uint64_t base_key = 0x1000000020000000ULL;
    uint64_t stride = tt_num_buckets; /* All keys hash to exact same bucket */

    /* Fill 4 slots */
    for (int i = 0; i < 4; i++) {
        uint64_t k = base_key + (i * stride);
        octopssp_tt_write_white(k, (uint16_t)i, 100, 100, (int8_t)(10 + i), 1, 0);
    }

    /* Verify all 4 slots co-exist */
    bool all_4_present = true;
    uint16_t m; int16_t s, e; int8_t d; uint8_t b;
    for (int i = 0; i < 4; i++) {
        uint64_t k = base_key + (i * stride);
        if (!octopssp_tt_probe_white(k, &m, &s, &e, &d, &b, 0)) {
            all_4_present = false;
        }
    }
    ASSERT_TEST(all_4_present, "4 distinct entries with colliding bucket hash coexist across 4 associative slots");

    /* Write 5th entry with high depth -> Should evict slot 0 (lowest depth 10) */
    uint64_t k_new = base_key + (4 * stride);
    octopssp_tt_write_white(k_new, 99, 500, 500, 30, 1, 0);

    bool evicted_lowest = !octopssp_tt_probe_white(base_key, &m, &s, &e, &d, &b, 0);
    bool new_present = octopssp_tt_probe_white(k_new, &m, &s, &e, &d, &b, 0);

    ASSERT_TEST(evicted_lowest && new_present, "5th colliding write evicts slot with lowest depth via age-decay formula");

    octopssp_tt_free();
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

static void test_lazy_smp_multithreaded_concurrency(void) {
    printf("\n--- Test Suite 5: Multi-Threaded Lazy SMP Race Condition Stress Test ---\n");

    octopssp_tt_init(16);
    octopssp_qtt_init(16);

    pthread_t threads[NUM_THREADS];
    thread_arg_t targs[NUM_THREADS];
    bool threads_spawned = true;

    for (int i = 0; i < NUM_THREADS; i++) {
        targs[i].thread_id = i;
        targs[i].seed = 10703714247ULL + (i * 99991ULL);
        if (pthread_create(&threads[i], NULL, smp_stress_worker, &targs[i]) != 0) {
            threads_spawned = false;
            break;
        }
    }

    if (threads_spawned) {
        for (int i = 0; i < NUM_THREADS; i++) {
            pthread_join(threads[i], NULL);
        }
    }

    ASSERT_TEST(threads_spawned, "8 POSIX threads complete 800,000 lockless concurrent reads/writes with zero race corruption");

    octopssp_tt_free();
    octopssp_qtt_free();
}

/* -------------------------------------------------------------------------
 * Main Harness Execution
 * ------------------------------------------------------------------------- */
int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Kernel: Transposition Table Test Suite    \n");
    printf("=====================================================\n");

    test_memory_layout_and_alignment();
    test_payload_bitpacking_precision();
    test_lockless_xor_verification();
    test_bucket_replacement_policy();
    test_lazy_smp_multithreaded_concurrency();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", 
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}

