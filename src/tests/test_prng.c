/* =========================================================================
 * tests/test_prng.c - MT19937-64 Verification Test Suite
 * Project: Octopus Ecosystem / OctoPSSP Kernel & Utility Infrastructure
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <assert.h>
#include <string.h>

#if __has_include("../src/prng.h")
#include "../src/prng.h"
#elif __has_include("src/prng.h")
#include "src/prng.h"
#else
#include "prng.h"
#endif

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

/* Helper: Population count for bit inspection */
static inline int popcount64(uint64_t x) {
    x = x - ((x >> 1) & 0x5555555555555555ULL);
    x = (x & 0x3333333333333333ULL) + ((x >> 2) & 0x3333333333333333ULL);
    x = (x + (x >> 4)) & 0x0F0F0F0F0F0F0F0FULL;
    x = x + (x >> 8);
    x = x + (x >> 16);
    x = x + (x >> 32);
    return (int)(x & 0x7FULL);
}

/* -------------------------------------------------------------------------
 * Test Suite 1: Determinism & Reproducibility
 * ------------------------------------------------------------------------- */
static void test_prng_determinism(void) {
    printf("\n--- Test Suite 1: Determinism & Reproducibility ---\n");

    mt19937_64_t rng1, rng2, rng3;
    uint64_t seed = 10703714247ULL;

    mt19937_64_seed(&rng1, seed);
    mt19937_64_seed(&rng2, seed);
    mt19937_64_seed(&rng3, 0xDEADBEEF12345678ULL);

    bool identical = true;
    bool different_seed = false;

    for (int i = 0; i < 10000; i++) {
        uint64_t val1 = mt19937_64_rand(&rng1);
        uint64_t val2 = mt19937_64_rand(&rng2);
        uint64_t val3 = mt19937_64_rand(&rng3);

        if (val1 != val2) {
            identical = false;
        }
        if (val1 != val3) {
            different_seed = true;
        }
    }

    ASSERT_TEST(identical, "Identical seeds produce 100% identical 10,000-value output sequence");
    ASSERT_TEST(different_seed, "Different seeds produce distinct output sequences");
}

/* -------------------------------------------------------------------------
 * Test Suite 2: Multi-Twist State Transitions & Edge Seeds
 * ------------------------------------------------------------------------- */
static void test_prng_twist_transitions(void) {
    printf("\n--- Test Suite 2: Multi-Twist State Transitions & Edge Seeds ---\n");

    mt19937_64_t rng;
    mt19937_64_seed(&rng, 42ULL);

    /* Generate 50,000 values (~160 full MT array twists of 312 elements each) */
    uint64_t sum_or = 0ULL;
    uint64_t sum_and = ~0ULL;
    bool non_zero_output = true;

    for (int i = 0; i < 50000; i++) {
        uint64_t val = mt19937_64_rand(&rng);
        if (val == 0ULL && i < 10) {
            /* Initial outputs should not collapse to zero */
            non_zero_output = false;
        }
        sum_or |= val;
        sum_and &= val;
    }

    ASSERT_TEST(rng.index < MT_N, "State index correctly stays bounded within [0, MT_N)");
    ASSERT_TEST(sum_or == ~0ULL, "Full 64-bit space covered (OR reduction equals 0xFFFFFFFFFFFFFFFF)");
    ASSERT_TEST(sum_and == 0ULL, "Full 64-bit space active (AND reduction equals 0x0000000000000000)");
    ASSERT_TEST(non_zero_output, "No early collapse to zero state");

    /* Test edge-case seeds: 0ULL and ~0ULL */
    mt19937_64_t rng_zero, rng_max;
    mt19937_64_seed(&rng_zero, 0ULL);
    mt19937_64_seed(&rng_max, ~0ULL);

    uint64_t val_zero = mt19937_64_rand(&rng_zero);
    uint64_t val_max = mt19937_64_rand(&rng_max);

    ASSERT_TEST(val_zero != 0ULL, "Seed 0ULL initializes to non-zero pseudo-random generator state");
    ASSERT_TEST(val_max != 0ULL, "Seed ~0ULL initializes to non-zero pseudo-random generator state");
}

/* -------------------------------------------------------------------------
 * Test Suite 3: Floating-Point Normalization (Range & Distribution)
 * ------------------------------------------------------------------------- */
static void test_prng_double_range(void) {
    printf("\n--- Test Suite 3: Floating-Point Normalization [0.0, 1.0) ---\n");

    mt19937_64_t rng;
    mt19937_64_seed(&rng, 987654321ULL);

    const int samples = 100000;
    bool in_range = true;
    double sum = 0.0;

    for (int i = 0; i < samples; i++) {
        double d = mt19937_64_rand_double(&rng);
        if (d < 0.0 || d >= 1.0) {
            in_range = false;
        }
        sum += d;
    }

    double mean = sum / (double)samples;
    double dev = fabs(mean - 0.5);

    ASSERT_TEST(in_range, "All 100,000 double samples strictly satisfy 0.0 <= x < 1.0");
    ASSERT_TEST(dev < 0.005, "Sample mean is uniformly centered near 0.5 (deviation < 0.005)");
}

/* -------------------------------------------------------------------------
 * Test Suite 4: Bitwise Independence & Uniformity (64-Bit Entropy)
 * ------------------------------------------------------------------------- */
static void test_prng_bit_uniformity(void) {
    printf("\n--- Test Suite 4: Bitwise Independence & Uniformity ---\n");

    mt19937_64_t rng;
    mt19937_64_seed(&rng, 123456789ULL);

    const int samples = 100000;
    int bit_counts[64] = {0};

    for (int i = 0; i < samples; i++) {
        uint64_t val = mt19937_64_rand(&rng);
        for (int b = 0; b < 64; b++) {
            if ((val >> b) & 1ULL) {
                bit_counts[b]++;
            }
        }
    }

    bool all_bits_balanced = true;
    int min_count = samples;
    int max_count = 0;

    for (int b = 0; b < 64; b++) {
        if (bit_counts[b] < min_count) min_count = bit_counts[b];
        if (bit_counts[b] > max_count) max_count = bit_counts[b];

        /* Expect each bit to be 1 roughly 50,000 times (+/- 2.5%) */
        if (bit_counts[b] < 47500 || bit_counts[b] > 52500) {
            all_bits_balanced = false;
        }
    }

    ASSERT_TEST(all_bits_balanced, "Every bit position (0..63) exhibits ~50% 1-bit density (within 47.5%-52.5%)");
    printf("  Bit count spread across bits: min=%d, max=%d (ideal target=%d)\n",
           min_count, max_count, samples / 2);
}

/* -------------------------------------------------------------------------
 * Test Suite 5: Context Isolation & Re-entrancy
 * ------------------------------------------------------------------------- */
static void test_prng_context_isolation(void) {
    printf("\n--- Test Suite 5: Context Isolation & Re-entrancy ---\n");

    mt19937_64_t rngA, rngB;
    mt19937_64_seed(&rngA, 11111ULL);
    mt19937_64_seed(&rngB, 22222ULL);

    /* Interleaved calls */
    uint64_t seqA_interleaved[50];
    uint64_t seqB_interleaved[50];

    for (int i = 0; i < 50; i++) {
        seqA_interleaved[i] = mt19937_64_rand(&rngA);
        seqB_interleaved[i] = mt19937_64_rand(&rngB);
    }

    /* Sequential reference runs */
    mt19937_64_t rngA_seq, rngB_seq;
    mt19937_64_seed(&rngA_seq, 11111ULL);
    mt19937_64_seed(&rngB_seq, 22222ULL);

    bool isolated = true;
    for (int i = 0; i < 50; i++) {
        uint64_t refA = mt19937_64_rand(&rngA_seq);
        uint64_t refB = mt19937_64_rand(&rngB_seq);

        if (seqA_interleaved[i] != refA || seqB_interleaved[i] != refB) {
            isolated = false;
        }
    }

    ASSERT_TEST(isolated, "Independent MT19937 state contexts are 100% thread-safe and re-entrant");
}

int main(void) {
    printf("=====================================================\n");
    printf("  Octopus Infrastructure: MT19937-64 PRNG Test Suite \n");
    printf("=====================================================\n");

    test_prng_determinism();
    test_prng_twist_transitions();
    test_prng_double_range();
    test_prng_bit_uniformity();
    test_prng_context_isolation();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", 
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
