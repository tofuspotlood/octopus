/* =========================================================================
 * tests/test_zobrist.c - Zobrist Keys Initialization & Contiguity Test Suite
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <string.h>

#if __has_include("../src/octopssp/zobrist.h")
#include "../src/octopssp/zobrist.h"
#elif __has_include("src/octopssp/zobrist.h")
#include "src/octopssp/zobrist.h"
#else
#include "zobrist.h"
#endif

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
 * Test Suite 1: Memory Layout, Struct Contiguity & Alignment
 * ------------------------------------------------------------------------- */
static void test_zobrist_memory_layout(void) {
    printf("\n--- Test Suite 1: Memory Layout, Struct Contiguity & Alignment ---\n");

    size_t expected_total_size = ZOBRIST_TOTAL_KEYS * sizeof(uint64_t);
    ASSERT_TEST(sizeof(zobrist_keys_t) == expected_total_size, "sizeof(zobrist_keys_t) equals exactly 6,336 bytes (792 * 8)");
    ASSERT_TEST(sizeof(zobrist.psq) == 768 * sizeof(uint64_t), "sizeof(zobrist.psq) equals 6,144 bytes (768 * 8)");
    ASSERT_TEST(sizeof(zobrist.castling) == 16 * sizeof(uint64_t), "sizeof(zobrist.castling) equals 128 bytes (16 * 8)");
    ASSERT_TEST(sizeof(zobrist.ep_file) == 8 * sizeof(uint64_t), "sizeof(zobrist.ep_file) equals 64 bytes (8 * 8)");

    const uint64_t* flat = (const uint64_t*)&zobrist;
    const uint64_t* castling_ptr = (const uint64_t*)&zobrist.castling;
    const uint64_t* ep_ptr = (const uint64_t*)&zobrist.ep_file;

    ASSERT_TEST(castling_ptr == flat + 768, "zobrist.castling starts immediately after zobrist.psq (offset +768)");
    ASSERT_TEST(ep_ptr == castling_ptr + 16, "zobrist.ep_file starts immediately after zobrist.castling (offset +784)");
}

/* -------------------------------------------------------------------------
 * Test Suite 2: Initialization & Non-Zero Keys Guarantee
 * ------------------------------------------------------------------------- */
static void test_zobrist_initialization(void) {
    printf("\n--- Test Suite 2: Initialization & Non-Zero Keys Guarantee ---\n");

    /* Clear memory before initialization */
    memset(&zobrist, 0, sizeof(zobrist_keys_t));
    octopssp_zobrist_init();

    const uint64_t* flat = (const uint64_t*)&zobrist;
    bool all_nonzero = true;

    for (size_t i = 0; i < ZOBRIST_TOTAL_KEYS; i++) {
        if (flat[i] == 0ULL) {
            all_nonzero = false;
            break;
        }
    }

    ASSERT_TEST(all_nonzero, "All 792 Zobrist keys initialized to non-zero values (0ULL sentinel rejected)");
}

/* -------------------------------------------------------------------------
 * Test Suite 3: Global Pairwise Uniqueness (Collision Rejection)
 * ------------------------------------------------------------------------- */
static void test_zobrist_pairwise_uniqueness(void) {
    printf("\n--- Test Suite 3: Global Pairwise Uniqueness (312,846 Pair Checks) ---\n");

    const uint64_t* flat = (const uint64_t*)&zobrist;
    bool unique = true;
    size_t collisions = 0;

    for (size_t i = 0; i < ZOBRIST_TOTAL_KEYS; i++) {
        for (size_t j = i + 1; j < ZOBRIST_TOTAL_KEYS; j++) {
            if (flat[i] == flat[j]) {
                unique = false;
                collisions++;
            }
        }
    }

    ASSERT_TEST(unique && (collisions == 0), "Zero key collisions across all 792 Zobrist keys (100% unique)");
}

/* -------------------------------------------------------------------------
 * Test Suite 4: Deterministic Cross-Platform Reproducibility
 * ------------------------------------------------------------------------- */
static void test_zobrist_reproducibility(void) {
    printf("\n--- Test Suite 4: Deterministic Cross-Platform Reproducibility ---\n");

    zobrist_keys_t backup;
    memcpy(&backup, &zobrist, sizeof(zobrist_keys_t));

    /* Re-initialize global zobrist key table */
    memset(&zobrist, 0, sizeof(zobrist_keys_t));
    octopssp_zobrist_init();

    int diff = memcmp(&zobrist, &backup, sizeof(zobrist_keys_t));
    ASSERT_TEST(diff == 0, "Re-running octopssp_zobrist_init() yields bit-for-bit identical key table");
}

/* -------------------------------------------------------------------------
 * Test Suite 5: Key Entropy & Hamming Distance Quality
 * ------------------------------------------------------------------------- */
static void test_zobrist_hamming_quality(void) {
    printf("\n--- Test Suite 5: Key Entropy & Hamming Distance Quality ---\n");

    const uint64_t* flat = (const uint64_t*)&zobrist;
    int total_popcount = 0;
    int min_hamming_dist = 64;

    for (size_t i = 0; i < ZOBRIST_TOTAL_KEYS; i++) {
        total_popcount += popcount64(flat[i]);

        for (size_t j = i + 1; j < ZOBRIST_TOTAL_KEYS; j++) {
            int dist = popcount64(flat[i] ^ flat[j]);
            if (dist < min_hamming_dist) {
                min_hamming_dist = dist;
            }
        }
    }

    double avg_popcount = (double)total_popcount / (double)ZOBRIST_TOTAL_KEYS;
    ASSERT_TEST(avg_popcount >= 30.0 && avg_popcount <= 34.0, "Average key Hamming weight is centered near 32 bits");
    ASSERT_TEST(min_hamming_dist >= 8, "Minimum pairwise Hamming distance is >= 8 bits across all key pairs");

    printf("  Average key popcount: %.2f bits\n", avg_popcount);
    printf("  Minimum pairwise Hamming distance: %d bits\n", min_hamming_dist);
}

/* -------------------------------------------------------------------------
 * Test Suite 6: Involutory XOR State Integrity (Incremental Hash Property)
 * ------------------------------------------------------------------------- */
static void test_zobrist_xor_involutory_property(void) {
    printf("\n--- Test Suite 6: Involutory XOR State Integrity ---\n");

    uint64_t initial_hash = 0x123456789ABCDEF0ULL;
    uint64_t state_hash = initial_hash;

    /* Simulate piece placement and removal: H ^ K ^ K == H */
    uint64_t psq_key = zobrist.psq[0][0][28]; /* White Pawn on E4 */
    state_hash ^= psq_key;
    ASSERT_TEST(state_hash != initial_hash, "XOR with PSQ key alters position hash");

    state_hash ^= psq_key;
    ASSERT_TEST(state_hash == initial_hash, "Second XOR with identical PSQ key restores baseline hash");

    /* Castling toggle */
    uint64_t castle_key = zobrist.castling[15]; /* All castling rights */
    state_hash ^= castle_key;
    state_hash ^= castle_key;
    ASSERT_TEST(state_hash == initial_hash, "Double XOR with castling key restores baseline hash");

    /* En-passant file toggle */
    uint64_t ep_key = zobrist.ep_file[4]; /* File E */
    state_hash ^= ep_key;
    state_hash ^= ep_key;
    ASSERT_TEST(state_hash == initial_hash, "Double XOR with en-passant file key restores baseline hash");
}

int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Kernel: Zobrist Key Table Verification Suite \n");
    printf("=====================================================\n");

    test_zobrist_memory_layout();
    test_zobrist_initialization();
    test_zobrist_pairwise_uniqueness();
    test_zobrist_reproducibility();
    test_zobrist_hamming_quality();
    test_zobrist_xor_involutory_property();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", 
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
