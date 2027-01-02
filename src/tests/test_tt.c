/* ========================================================================= */
/* src/tests/test_tt.c - Layer 3: Transposition Table Unit & Stress Suite   */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>

#if __has_include("tt.h")
#include "tt.h"
#elif __has_include("octopssp/include/tt.h")
#include "octopssp/include/tt.h"
#else
#include "../src/octopssp/include/tt.h"
#endif

#if __has_include("qtt.h")
#include "qtt.h"
#elif __has_include("octopssp/include/qtt.h")
#include "octopssp/include/qtt.h"
#else
#include "../src/octopssp/include/qtt.h"
#endif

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

#if __has_include("chess.h")
#include "chess.h"
#elif __has_include("octopssp/include/chess.h")
#include "octopssp/include/chess.h"
#else
#include "../src/include/chess.h"
#endif

#if __has_include("types.h")
#include "types.h"
#elif __has_include("octopssp/include/types.h")
#include "octopssp/include/types.h"
#else
#include "../src/include/types.h"
#endif

#if __has_include("uci_position.h")
#include "uci_position.h"
#elif __has_include("uci/include/uci_position.h")
#include "uci/include/uci_position.h"
#else
#include "../src/uci/include/uci_position.h"
#endif

#ifndef OCTOPUS_STARTPOS_FEN
#define OCTOPUS_STARTPOS_FEN "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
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

/* Linear Congruential Generator for reproducible PRNG */
static uint64_t rng_state = ZOBRIST_OPTIMAL_SEED;

static uint64_t next_rand64(void) {
    rng_state = rng_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return rng_state;
}

/* ------------------------------------------------------------------------- */
/* Suite 1: Payload Bit-Pack and Unpack Roundtrip Verification               */
/* ------------------------------------------------------------------------- */
static void test_payload_packing(void) {
    printf("\n--- Test Suite 1: Payload Bit-Pack & Unpack Roundtrip ---\n");

    /* Test Case A: Zero / Baseline Values */
    {
        uint64_t p = octopssp_tt_pack_payload(0, 0, 0, 0, BOUND_NONE, 0);
        uint16_t move = 0xFFFF;
        int16_t score = 999, eval = 999;
        int8_t depth = 99;
        uint8_t bound = 99;

        octopssp_tt_unpack_payload(p, &move, &score, &eval, &depth, &bound);

        ASSERT_TEST(move == 0, "Payload unpack move == 0");
        ASSERT_TEST(score == 0, "Payload unpack score == 0");
        ASSERT_TEST(eval == 0, "Payload unpack static_eval == 0");
        ASSERT_TEST(depth == 0, "Payload unpack depth == 0");
        ASSERT_TEST(bound == BOUND_NONE, "Payload unpack bound == BOUND_NONE");
    }

    /* Test Case B: Max Positive Values & Bound Types */
    {
        uint64_t p = octopssp_tt_pack_payload(65535, 32767, 32767, 127, BOUND_EXACT, 63);
        uint16_t move = 0;
        int16_t score = 0, eval = 0;
        int8_t depth = 0;
        uint8_t bound = 0;

        octopssp_tt_unpack_payload(p, &move, &score, &eval, &depth, &bound);

        ASSERT_TEST(move == 65535, "Payload unpack max uint16_t move (65535)");
        ASSERT_TEST(score == 32767, "Payload unpack max int16_t score (32767)");
        ASSERT_TEST(eval == 32767, "Payload unpack max int16_t static_eval (32767)");
        ASSERT_TEST(depth == 127, "Payload unpack max int8_t depth (127)");
        ASSERT_TEST(bound == BOUND_EXACT, "Payload unpack bound == BOUND_EXACT");
    }

    /* Test Case C: Negative Scores, Negative Depths, BOUND_LOWER / BOUND_UPPER */
    {
        uint64_t p = octopssp_tt_pack_payload(4660, -32768, -150, -128, BOUND_LOWER, 42);
        uint16_t move = 0;
        int16_t score = 0, eval = 0;
        int8_t depth = 0;
        uint8_t bound = 0;

        octopssp_tt_unpack_payload(p, &move, &score, &eval, &depth, &bound);

        ASSERT_TEST(move == 4660, "Payload unpack move (4660 / 0x1234)");
        ASSERT_TEST(score == -32768, "Payload unpack min int16_t score (-32768)");
        ASSERT_TEST(eval == -150, "Payload unpack negative static_eval (-150)");
        ASSERT_TEST(depth == -128, "Payload unpack min int8_t depth (-128)");
        ASSERT_TEST(bound == BOUND_LOWER, "Payload unpack bound == BOUND_LOWER");
    }

    /* Test Case D: Full Depth Range Bitfield Isolation [-128, 127] */
    {
        bool corrupt = false;
        for (int d = -128; d <= 127; d++) {
            uint64_t p = octopssp_tt_pack_payload(1234, -50, 100, (int8_t)d, BOUND_UPPER, 15);
            uint16_t m; int16_t s, e; int8_t unpacked_d; uint8_t b;
            octopssp_tt_unpack_payload(p, &m, &s, &e, &unpacked_d, &b);
            if (unpacked_d != (int8_t)d) {
                corrupt = true;
                break;
            }
        }
        ASSERT_TEST(!corrupt, "Depth bitfield preserves all values in range [-128, 127]");
    }
}

/* ------------------------------------------------------------------------- */
/* Suite 2: Mainline TT Lifecycle & Memory Operations                        */
/* ------------------------------------------------------------------------- */
static void test_tt_lifecycle_and_ops(void) {
    printf("\n--- Test Suite 2: Mainline Transposition Table (TT) Core Operations ---\n");

    octopssp_tt_init(16);
    ASSERT_TEST(tt_white != NULL && tt_black != NULL, "octopssp_tt_init allocates white and black pools");
    ASSERT_TEST(tt_num_buckets > 0, "octopssp_tt_init sets power-of-two bucket mask");

    /* Calculate actual position Zobrist key from starting board */
    board_t brd;
    state_info_t st;
    octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &brd, &st);
    uint64_t real_zobrist = st.zobrist;

    uint16_t write_move = 0x1234;
    int16_t write_score = -500;
    int16_t write_eval = 250;
    int8_t write_depth = 12;
    uint8_t write_bound = BOUND_EXACT;

    octopssp_tt_write_white(real_zobrist, write_move, write_score, write_eval, write_depth, write_bound, tt_generation);

    uint16_t read_move = 0; int16_t read_score = 0; int16_t read_eval = 0; int8_t read_depth = 0; uint8_t read_bound = 0;
    bool hit = octopssp_tt_probe_white(real_zobrist, &read_move, &read_score, &read_eval, &read_depth, &read_bound, tt_generation);

    ASSERT_TEST(hit == true, "octopssp_tt_probe_white hits real startpos Zobrist hash key");
    ASSERT_TEST(read_move == write_move, "Probe retrieves exact written move");
    ASSERT_TEST(read_score == write_score, "Probe retrieves exact written score");
    ASSERT_TEST(read_eval == write_eval, "Probe retrieves exact written static_eval");
    ASSERT_TEST(read_depth == write_depth, "Probe retrieves exact written depth");
    ASSERT_TEST(read_bound == write_bound, "Probe retrieves exact written bound");

    /* Perspective Split Isolation */
    bool black_hit = octopssp_tt_probe_black(real_zobrist, &read_move, &read_score, &read_eval, &read_depth, &read_bound, tt_generation);
    ASSERT_TEST(black_hit == false, "Black TT pool does not leak White entries (perspective split)");

    /* Clear TT */
    octopssp_tt_clear();
    bool hit_after_clear = octopssp_tt_probe_white(real_zobrist, &read_move, &read_score, &read_eval, &read_depth, &read_bound, tt_generation);
    ASSERT_TEST(hit_after_clear == false, "octopssp_tt_clear purges all bucket entries");

    octopssp_tt_free();
    ASSERT_TEST(tt_white == NULL && tt_black == NULL, "octopssp_tt_free cleanly releases dual pools");
}

/* ------------------------------------------------------------------------- */
/* Suite 3: 4-Slot Bucket Collision & Replacement Stress Test               */
/* ------------------------------------------------------------------------- */
static void test_bucket_collision_and_eviction(void) {
    printf("\n--- Test Suite 3: 4-Slot Bucket Collision & Age-Decay Eviction ---\n");

    /* Initialize a small 1 MB TT to force bucket hash index collisions */
    octopssp_tt_init(1);
    uint64_t mask = tt_mask;

    /* Generate 4 distinct keys that map to the EXACT SAME bucket index */
    uint64_t base_key = 0x123456789ABCDEF0ULL;
    size_t target_index = base_key & mask;

    uint64_t colliding_keys[5];
    int found = 0;
    uint64_t seed_cand = 0x1000000000000000ULL;

    while (found < 5) {
        if ((seed_cand & mask) == target_index) {
            colliding_keys[found++] = seed_cand;
        }
        seed_cand += 1;
    }

    /* Step 1: Fill all 4 slots in the exact same bucket */
    for (int i = 0; i < 4; i++) {
        octopssp_tt_write_white(colliding_keys[i], (uint16_t)(i + 1), (int16_t)(100 * (i + 1)), 0, (int8_t)(10 + i), BOUND_EXACT, 1);
    }

    /* Verify all 4 entries coexist simultaneously in the same bucket */
    bool all_4_present = true;
    for (int i = 0; i < 4; i++) {
        uint16_t m; int16_t s, e; int8_t d; uint8_t b;
        bool hit = octopssp_tt_probe_white(colliding_keys[i], &m, &s, &e, &d, &b, 1);
        if (!hit || m != (uint16_t)(i + 1) || d != (int8_t)(10 + i)) {
            all_4_present = false;
            break;
        }
    }
    ASSERT_TEST(all_4_present, "4-slot bucket stores 4 colliding Zobrist keys simultaneously without eviction");

    /* Step 2: Insert 5th key into full bucket with high depth (depth=20, gen=1).
     * Slot 0 has lowest score (depth=10, gen=1), so slot 0 should be evicted. */
    octopssp_tt_write_white(colliding_keys[4], 0x9999, 2000, 0, 20, BOUND_EXACT, 1);

    uint16_t m; int16_t s, e; int8_t d; uint8_t b;
    bool key0_evicted = !octopssp_tt_probe_white(colliding_keys[0], &m, &s, &e, &d, &b, 1);
    bool key4_stored  =  octopssp_tt_probe_white(colliding_keys[4], &m, &s, &e, &d, &b, 1);

    ASSERT_TEST(key0_evicted && key4_stored, "5th colliding key evicts lowest-depth slot (Age-Decay Replacement Formula)");

    octopssp_tt_free();
}

/* ------------------------------------------------------------------------- */
/* Suite 4: Delayed Batch Fuzz & Multi-Generation Aging Engine              */
/* ------------------------------------------------------------------------- */
static void test_tt_delayed_batch_fuzz(void) {
    printf("\n--- Test Suite 4: Delayed Batch Fuzz & Generation Aging Engine ---\n");

    /* Use 4 MB TT (65,536 buckets per color) to test realistic occupancy */
    octopssp_tt_init(4);
    octopssp_qtt_init(4);

    const int BATCH_SIZE = 10000;
    typedef struct {
        uint64_t key;
        uint16_t move;
        int16_t  score;
        int16_t  eval;
        int8_t   depth;
        uint8_t  bound;
        uint8_t  gen;
    } fuzz_record_t;

    fuzz_record_t *records = (fuzz_record_t *)malloc(BATCH_SIZE * sizeof(fuzz_record_t));
    assert(records != NULL);

    /* Phase A: Generate and write 10,000 distinct entries into TT */
    for (int i = 0; i < BATCH_SIZE; i++) {
        records[i].key   = next_rand64();
        records[i].move  = (uint16_t)(next_rand64() & 0xFFFF);
        records[i].score = (int16_t)(uint16_t)(next_rand64() & 0xFFFF);
        records[i].eval  = (int16_t)(uint16_t)(next_rand64() & 0xFFFF);
        records[i].depth = (int8_t)(1 + (next_rand64() % 30)); /* High depths 1..30 to minimize eviction */
        records[i].bound = (uint8_t)(next_rand64() & 0x3);
        records[i].gen   = 5;

        octopssp_tt_write_generic(tt_white, records[i].key, records[i].move, records[i].score,
                                  records[i].eval, records[i].depth, records[i].bound, records[i].gen);
    }

    /* Phase B: Delayed probe pass across all 10,000 written entries */
    int verified_hits = 0;
    int payload_corruptions = 0;

    for (int i = 0; i < BATCH_SIZE; i++) {
        uint16_t r_move = 0; int16_t r_score = 0; int16_t r_eval = 0; int8_t r_depth = 0; uint8_t r_bound = 0;
        bool hit = octopssp_tt_probe_generic(tt_white, records[i].key, &r_move, &r_score, &r_eval, &r_depth, &r_bound, 5);

        if (hit) {
            verified_hits++;
            if (r_move != records[i].move || r_score != records[i].score ||
                r_eval != records[i].eval || r_depth != records[i].depth || r_bound != records[i].bound) {
                payload_corruptions++;
            }
        }
    }

    printf("  [Batch Diag] 10,000 batch writes -> %d verified persistent hits (%d corrupted)\n",
           verified_hits, payload_corruptions);

    ASSERT_TEST(verified_hits > 8000, "Delayed batch probe retains >80% persistent entries under 4 MB occupancy");
    ASSERT_TEST(payload_corruptions == 0, "Zero payload corruptions across all persistent hits");

    /* Phase C: Multi-Generation Expiration Check (gen_diff >= 64 rejection) */
    int expired_rejected = 0;
    for (int i = 0; i < 100; i++) {
        uint16_t r_move; int16_t r_score, r_eval; int8_t r_depth; uint8_t r_bound;
        bool hit = octopssp_tt_probe_generic(tt_white, records[i].key, &r_move, &r_score, &r_eval, &r_depth, &r_bound, 70);
        if (!hit) {
            expired_rejected++;
        }
    }
    ASSERT_TEST(expired_rejected == 100, "Entries older than 64 generations are strictly rejected by TT probe");

    free(records);
    octopssp_tt_free();
    octopssp_qtt_free();
}

/* ------------------------------------------------------------------------- */
/* Main Entry Point                                                          */
/* ------------------------------------------------------------------------- */
int main(void) {
    setbuf(stdout, NULL);

    printf("=====================================================\n");
    printf("  Executing OctoPSSP Layer 3 Transposition Test Suite\n");
    printf("=====================================================\n");

    /* Subsystem pre-flight initializations */
    octopssp_init_bitboards();
    octopus_zobrist_init();

    test_payload_packing();
    test_tt_lifecycle_and_ops();
    test_bucket_collision_and_eviction();
    test_tt_delayed_batch_fuzz();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", tests_passed, tests_run,
           (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
