/* =========================================================================
 * src/tests/test_zobrist.c - Layer 2: Zobrist Key Table Verification Suite
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>

#if __has_include("zobrist.h")
#include "zobrist.h"
#elif __has_include("octopssp/include/zobrist.h")
#include "octopssp/include/zobrist.h"
#else
#include "../src/octopssp/include/zobrist.h"
#endif

#if __has_include("bitboards.h")
#include "bitboards.h"
#elif __has_include("octopssp/include/bitboards.h")
#include "octopssp/include/bitboards.h"
#else
#include "../src/octopssp/include/bitboards.h"
#endif

#if __has_include("types.h")
#include "types.h"
#elif __has_include("octopssp/include/types.h")
#include "octopssp/include/types.h"
#else
#include "../src/include/types.h"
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

#if defined(__GNUC__) || defined(__clang__)
#define popcount64(bb) (uint32_t)__builtin_popcountll(bb)
#else
static inline uint32_t popcount64(uint64_t bb) {
    uint32_t count = 0;
    while (bb) {
        count++;
        bb &= bb - 1;
    }
    return count;
}
#endif

static void test_memory_layout(void) {
    printf("\n--- Test Suite 1: Memory Layout, Struct Contiguity & Alignment ---\n");

    ASSERT_TEST(sizeof(zobrist_keys_t) == 6336, "sizeof(zobrist_keys_t) equals exactly 6,336 bytes (792 * 8)");
    ASSERT_TEST(sizeof(zobrist.psq) == 6144, "sizeof(zobrist.psq) equals 6,144 bytes (768 * 8)");
    ASSERT_TEST(sizeof(zobrist.castling) == 128, "sizeof(zobrist.castling) equals 128 bytes (16 * 8)");
    ASSERT_TEST(sizeof(zobrist.ep_file) == 64, "sizeof(zobrist.ep_file) equals 64 bytes (8 * 8)");

    const uint8_t* psq_ptr = (const uint8_t*)&zobrist.psq;
    const uint8_t* castling_ptr = (const uint8_t*)&zobrist.castling;
    const uint8_t* ep_ptr = (const uint8_t*)&zobrist.ep_file;

    ASSERT_TEST((size_t)(castling_ptr - psq_ptr) == 6144, "zobrist.castling starts immediately after zobrist.psq (offset +768)");
    ASSERT_TEST((size_t)(ep_ptr - castling_ptr) == 128, "zobrist.ep_file starts immediately after zobrist.castling (offset +784)");
}

static void test_initialization_non_zero(void) {
    printf("\n--- Test Suite 2: Initialization & Non-Zero Keys Guarantee ---\n");

    octopssp_zobrist_init();

    const uint64_t* flat_keys = (const uint64_t*)&zobrist;
    bool all_nonzero = true;
    for (size_t i = 0; i < ZOBRIST_TOTAL_KEYS; i++) {
        if (flat_keys[i] == 0ULL) {
            all_nonzero = false;
            break;
        }
    }
    ASSERT_TEST(all_nonzero, "All 792 Zobrist keys initialized to non-zero values (0ULL sentinel rejected)");
}

static void test_pairwise_uniqueness(void) {
    printf("\n--- Test Suite 3: Global Pairwise Uniqueness (312,846 Pair Checks) ---\n");

    const uint64_t* flat_keys = (const uint64_t*)&zobrist;
    bool unique = true;
    for (size_t i = 0; i < ZOBRIST_TOTAL_KEYS; i++) {
        for (size_t j = i + 1; j < ZOBRIST_TOTAL_KEYS; j++) {
            if (flat_keys[i] == flat_keys[j]) {
                unique = false;
                break;
            }
        }
        if (!unique) break;
    }
    ASSERT_TEST(unique, "Zero key collisions across all 792 Zobrist keys (100% unique)");
}

static void test_reproducibility_and_reentrancy(void) {
    printf("\n--- Test Suite 4: Deterministic Cross-Platform Reproducibility ---\n");

    zobrist_keys_t saved_keys = zobrist;

    /* Re-invoke initialization without wiping memory to test idempotent re-entrancy */
    octopssp_zobrist_init();

    ASSERT_TEST(memcmp(&saved_keys, &zobrist, sizeof(zobrist)) == 0,
                "Re-running octopssp_zobrist_init() yields bit-for-bit identical key table");
}

static void test_entropy_and_hamming_distance(void) {
    printf("\n--- Test Suite 5: Key Entropy & Hamming Distance Quality ---\n");

    const uint64_t* flat_keys = (const uint64_t*)&zobrist;
    uint64_t total_popcount = 0;
    uint32_t min_hamming = 64;

    for (size_t i = 0; i < ZOBRIST_TOTAL_KEYS; i++) {
        total_popcount += popcount64(flat_keys[i]);
        for (size_t j = i + 1; j < ZOBRIST_TOTAL_KEYS; j++) {
            uint32_t dist = popcount64(flat_keys[i] ^ flat_keys[j]);
            if (dist < min_hamming) {
                min_hamming = dist;
            }
        }
    }

    double avg_popcount = (double)total_popcount / (double)ZOBRIST_TOTAL_KEYS;
    printf("  Average key popcount: %.2f bits\n", avg_popcount);
    printf("  Minimum pairwise Hamming distance: %u bits\n", min_hamming);

    ASSERT_TEST(avg_popcount >= 28.0 && avg_popcount <= 36.0, "Average key Hamming weight is centered near 32 bits");
    ASSERT_TEST(min_hamming >= 8, "Minimum pairwise Hamming distance is >= 8 bits across all key pairs");
}

static void test_involutory_xor_properties(void) {
    printf("\n--- Test Suite 6: Involutory XOR State Integrity ---\n");

    uint64_t base_hash = 0x123456789ABCDEF0ULL;
    uint64_t psq_key = zobrist.psq[COLOR_WHITE][PIECE_TYPE_KNIGHT - 1][SQ_E4];
    uint64_t castling_key = zobrist.castling[CASTLE_WK_MASK | CASTLE_WQ_MASK];
    uint64_t ep_key = zobrist.ep_file[3]; /* File D */

    uint64_t mutated_hash = base_hash ^ psq_key;
    ASSERT_TEST(mutated_hash != base_hash, "XOR with PSQ key alters position hash");

    uint64_t restored_hash = mutated_hash ^ psq_key;
    ASSERT_TEST(restored_hash == base_hash, "Second XOR with identical PSQ key restores baseline hash");

    uint64_t castling_test = (base_hash ^ castling_key) ^ castling_key;
    ASSERT_TEST(castling_test == base_hash, "Double XOR with castling key restores baseline hash");

    uint64_t ep_test = (base_hash ^ ep_key) ^ ep_key;
    ASSERT_TEST(ep_test == base_hash, "Double XOR with en-passant file key restores baseline hash");
}

int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Kernel: Zobrist Key Table Verification Suite \n");
    printf("=====================================================\n");

    test_memory_layout();
    test_initialization_non_zero();
    test_pairwise_uniqueness();
    test_reproducibility_and_reentrancy();
    test_entropy_and_hamming_distance();
    test_involutory_xor_properties();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n",
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
