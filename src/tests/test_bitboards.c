/* =========================================================================
 * tests/test_bitboards.c - Layer 2 Verification Test Suite & Fuzzer
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <string.h>

#include "types.h"
#include "bitboards.h"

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

static void clear_board(board_t* brd) {
    memset(brd, 0, sizeof(board_t));
}

static void set_piece(board_t* brd, square_t sq, color_t c, piece_type_t p) {
    bitboard_t bb = (1ULL << sq);
    
    if (c == COLOR_WHITE) {
        switch (p) {
            case PIECE_TYPE_PAWN:   brd->pawns_white   |= bb; break;
            case PIECE_TYPE_KNIGHT: brd->knights_white |= bb; break;
            case PIECE_TYPE_BISHOP: brd->bishops_white |= bb; break;
            case PIECE_TYPE_ROOK:   brd->rooks_white   |= bb; break;
            case PIECE_TYPE_QUEEN:  brd->queens_white  |= bb; break;
            case PIECE_TYPE_KING:   brd->king_white    |= bb; break;
            default: break;
        }
    } else {
        switch (p) {
            case PIECE_TYPE_PAWN:   brd->pawns_black   |= bb; break;
            case PIECE_TYPE_KNIGHT: brd->knights_black |= bb; break;
            case PIECE_TYPE_BISHOP: brd->bishops_black |= bb; break;
            case PIECE_TYPE_ROOK:   brd->rooks_black   |= bb; break;
            case PIECE_TYPE_QUEEN:  brd->queens_black  |= bb; break;
            case PIECE_TYPE_KING:   brd->king_black    |= bb; break;
            default: break;
        }
    }

    brd->all_pieces  |= bb;
    brd->file_pieces ^= file_lomask[sq];
    brd->a1h8_pieces ^= a1h8_lomask[sq];
    brd->a8h1_pieces ^= a8h1_lomask[sq];
}

/* -------------------------------------------------------------------------
 * Test Suite 1: Hardware Intrinsics
 * ------------------------------------------------------------------------- */
static void test_hardware_intrinsics(void) {
    printf("\n--- Test Suite: Hardware Intrinsics &amp; Bitwise Helpers ---\n");

    /* 1. Verify octopssp_tzcnt_u64 */
    bitboard_t b1 = (1ULL << 20); /* SQ_E3 */
    ASSERT_TEST(octopssp_tzcnt_u64(b1) == 20, "octopssp_tzcnt_u64 extracts LSB index 20");

    /* 2. Verify octopssp_blsr_u64 */
    bitboard_t b2 = (1ULL << 20) | (1ULL << 28);
    bitboard_t cleared = octopssp_blsr_u64(b2);
    ASSERT_TEST(cleared == (1ULL << 28), "octopssp_blsr_u64 clears lowest set bit");

    /* 3. Verify octopssp_popcnt_u64 */
    ASSERT_TEST(octopssp_popcnt_u64(b2) == 2, "octopssp_popcnt_u64 counts set bits correctly");

    /* 4. Exhaustive Verification of octopssp_andn_u64 (~not_mask &amp; target) */
    bitboard_t target = 0x3333333333333333ULL;
    bitboard_t mask_full = 0xFFFFFFFFFFFFFFFFULL;
    bitboard_t mask_zero = 0x0ULL;
    bitboard_t mask_alt  = 0x5555555555555555ULL;

    ASSERT_TEST(octopssp_andn_u64(mask_zero, target) == target,
                "octopssp_andn_u64 with zero mask returns target");

    ASSERT_TEST(octopssp_andn_u64(target, target) == 0ULL,
                "octopssp_andn_u64 with self mask returns zero");

    ASSERT_TEST(octopssp_andn_u64(mask_full, target) == 0ULL,
                "octopssp_andn_u64 with full mask returns zero");

    /* (~0x555... &amp; 0x333...) =&gt; 0xAAA... &amp; 0x333... =&gt; 0x2222222222222222 */
    ASSERT_TEST(octopssp_andn_u64(mask_alt, target) == 0x2222222222222222ULL,
                "octopssp_andn_u64 evaluates bitwise (~a &amp; b) correctly");

    /* Practical Move Generator Scenario: Masking out opponent threats */
    bitboard_t quiet_targets  = (1ULL << 20) | (1ULL << 28); /* SQ_E3 and SQ_E4 */
    bitboard_t opponent_threat = (1ULL << 20);               /* SQ_E3 is threatened */
    
    bitboard_t unthreatened = octopssp_andn_u64(opponent_threat, quiet_targets);
    ASSERT_TEST(unthreatened == (1ULL << 28),
                "octopssp_andn_u64 correctly filters threatened quiet targets");
}

/* -------------------------------------------------------------------------
 * Test Suite 2: Zero-Arithmetic Line Slicing
 * ------------------------------------------------------------------------- */
static void test_line_slicing(void) {
    printf("\n--- Test Suite 2: Zero-Arithmetic Line Slicing ---\n");
    board_t brd;
    clear_board(&brd);

    set_piece(&brd, SQ_D4, COLOR_WHITE, PIECE_TYPE_ROOK);
    set_piece(&brd, SQ_D8, COLOR_BLACK, PIECE_TYPE_ROOK);
    set_piece(&brd, SQ_A4, COLOR_WHITE, PIECE_TYPE_PAWN);
    set_piece(&brd, SQ_H4, COLOR_BLACK, PIECE_TYPE_QUEEN);

    uint8_t rank_vec = RANK_VECTOR(SQ_D4, &brd);
    ASSERT_TEST((rank_vec & 0x81) == 0x81, "RANK_VECTOR extracts horizontal occupancy");

    uint8_t file_vec = FILE_VECTOR(SQ_D4, &brd);
    ASSERT_TEST(file_vec != 0, "FILE_VECTOR extracts vertical occupancy");
}

/* -------------------------------------------------------------------------
 * Test Suite 3: Branchless 2D Ray Attack Lookups
 * ------------------------------------------------------------------------- */
static void test_ray_attacks(void) {
    printf("\n--- Test Suite 3: Branchless 2D Ray Attack Lookups ---\n");
    board_t brd;
    clear_board(&brd);

    set_piece(&brd, SQ_D4, COLOR_WHITE, PIECE_TYPE_ROOK);
    bitboard_t rook_atk = GET_ROOK_ATTACKS(SQ_D4, &brd);
    ASSERT_TEST(octopssp_popcnt_u64(rook_atk) == 14, "Rook attacks on empty board equal 14 squares");

    bitboard_t bishop_atk = GET_BISHOP_ATTACKS(SQ_D4, &brd);
    ASSERT_TEST(octopssp_popcnt_u64(bishop_atk) == 13, "Bishop attacks on empty board equal 13 squares");

    bitboard_t queen_atk = GET_QUEEN_ATTACKS(SQ_D4, &brd);
    ASSERT_TEST(queen_atk == (rook_atk | bishop_atk), "Queen attacks equal Rook OR Bishop attacks");
}

/* -------------------------------------------------------------------------
 * Test Suite 4: Perspective-Split Pin Rays
 * ------------------------------------------------------------------------- */
static void test_pin_rays(void) {
    printf("\n--- Test Suite 4: Perspective-Split Pin Rays ---\n");
    board_t brd;
    clear_board(&brd);

    set_piece(&brd, SQ_E1, COLOR_WHITE, PIECE_TYPE_KING);
    set_piece(&brd, SQ_E4, COLOR_WHITE, PIECE_TYPE_PAWN);
    set_piece(&brd, SQ_E8, COLOR_BLACK, PIECE_TYPE_ROOK);

    octopssp_init_pin_rays_white(&brd);
    ASSERT_TEST((brd.pinned_pieces & (1ULL << SQ_E4)) != 0, "White pawn on E4 flagged in pinned_pieces");

    bitboard_t ray = brd.pin_ray[SQ_E4];
    ASSERT_TEST((ray & (1ULL << SQ_E8)) != 0, "Pin ray on E4 includes E8 pinner square");
    ASSERT_TEST((ray & (1ULL << SQ_F4)) == 0, "Pin ray on E4 excludes off-ray F4 square");

    board_t brd2;
    clear_board(&brd2);
    set_piece(&brd2, SQ_G8, COLOR_BLACK, PIECE_TYPE_KING);
    set_piece(&brd2, SQ_F7, COLOR_BLACK, PIECE_TYPE_BISHOP);
    set_piece(&brd2, SQ_C4, COLOR_WHITE, PIECE_TYPE_BISHOP);

    octopssp_init_pin_rays_black(&brd2);
    ASSERT_TEST((brd2.pinned_pieces & (1ULL << SQ_F7)) != 0, "Black bishop on F7 flagged in pinned_pieces");
}

/* -------------------------------------------------------------------------
 * Naive Reference Raytracers for Differential Testing (Ground Truth)
 * ------------------------------------------------------------------------- */
static bitboard_t naive_rook_attacks(square_t sq, bitboard_t occ) {
    bitboard_t attacks = 0ULL;
    int r = sq / 8;
    int f = sq % 8;

    /* North (+8) */
    for (int nr = r + 1; nr < 8; nr++) {
        square_t target = nr * 8 + f;
        attacks |= (1ULL << target);
        if (occ & (1ULL << target)) break;
    }
    /* South (-8) */
    for (int nr = r - 1; nr >= 0; nr--) {
        square_t target = nr * 8 + f;
        attacks |= (1ULL << target);
        if (occ & (1ULL << target)) break;
    }
    /* East (+1) */
    for (int nf = f + 1; nf < 8; nf++) {
        square_t target = r * 8 + nf;
        attacks |= (1ULL << target);
        if (occ & (1ULL << target)) break;
    }
    /* West (-1) */
    for (int nf = f - 1; nf >= 0; nf--) {
        square_t target = r * 8 + nf;
        attacks |= (1ULL << target);
        if (occ & (1ULL << target)) break;
    }

    return attacks;
}

static bitboard_t naive_bishop_attacks(square_t sq, bitboard_t occ) {
    bitboard_t attacks = 0ULL;
    int r = sq / 8;
    int f = sq % 8;

    /* North-East (+9) */
    for (int nr = r + 1, nf = f + 1; nr < 8 && nf < 8; nr++, nf++) {
        square_t target = nr * 8 + nf;
        attacks |= (1ULL << target);
        if (occ & (1ULL << target)) break;
    }
    /* North-West (+7) */
    for (int nr = r + 1, nf = f - 1; nr < 8 && nf >= 0; nr++, nf--) {
        square_t target = nr * 8 + nf;
        attacks |= (1ULL << target);
        if (occ & (1ULL << target)) break;
    }
    /* South-East (-7) */
    for (int nr = r - 1, nf = f + 1; nr >= 0 && nf < 8; nr--, nf++) {
        square_t target = nr * 8 + nf;
        attacks |= (1ULL << target);
        if (occ & (1ULL << target)) break;
    }
    /* South-West (-9) */
    for (int nr = r - 1, nf = f - 1; nr >= 0 && nf >= 0; nr--, nf--) {
        square_t target = nr * 8 + nf;
        attacks |= (1ULL << target);
        if (occ & (1ULL << target)) break;
    }

    return attacks;
}

/* 64-bit Pseudo-Random Generator (Xorshift64) */
static uint64_t xorshift64(uint64_t* state) {
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    return *state = x;
}

/* -------------------------------------------------------------------------
 * Test Suite 5: Differential Fuzzing against Naive Raytracer
 * ------------------------------------------------------------------------- */
static void test_fuzz_bitboard_slicing(uint32_t iterations) {
    printf("\n--- Test Suite 5: Differential Fuzzing (%u iterations) ---\n", iterations);
    uint64_t rng = 0xDEADBEEF12345678ULL;
    bool all_passed = true;

    for (uint32_t iter = 0; iter < iterations; iter++) {
        board_t brd;
        memset(&brd, 0, sizeof(board_t));

        /* Generate random 64-bit occupancy mask */
        bitboard_t rand_occ = xorshift64(&rng);
        brd.all_pieces = rand_occ;

        /* Populate rotated bitboards from scratch via bit scanning */
        bitboard_t temp = rand_occ;
        while (temp) {
            square_t sq = (square_t)octopssp_tzcnt_u64(temp);
            brd.file_pieces ^= file_lomask[sq];
            brd.a1h8_pieces ^= a1h8_lomask[sq];
            brd.a8h1_pieces ^= a8h1_lomask[sq];
            temp = octopssp_blsr_u64(temp);
        }

        /* Test all 64 squares against naive raytracer */
        for (square_t sq = 0; sq < 64; sq++) {
            bitboard_t fast_rook = GET_ROOK_ATTACKS(sq, &brd);
            bitboard_t slow_rook = naive_rook_attacks(sq, rand_occ);

            if (fast_rook != slow_rook) {
                printf("[FAIL] Rook attack mismatch at sq %d on iter %u!\n", sq, iter);
                printf("  Fast: 0x%016llX\n  Slow: 0x%016llX\n", (unsigned long long)fast_rook, (unsigned long long)slow_rook);
                all_passed = false;
                assert(false);
            }

            bitboard_t fast_bishop = GET_BISHOP_ATTACKS(sq, &brd);
            bitboard_t slow_bishop = naive_bishop_attacks(sq, rand_occ);

            if (fast_bishop != slow_bishop) {
                printf("[FAIL] Bishop attack mismatch at sq %d on iter %u!\n", sq, iter);
                printf("  Fast: 0x%016llX\n  Slow: 0x%016llX\n", (unsigned long long)fast_bishop, (unsigned long long)slow_bishop);
                all_passed = false;
                assert(false);
            }
        }
    }

    ASSERT_TEST(all_passed, "Differential fuzzing 100% matched naive raytracer");
    printf("Successfully verified %u random positions (%llu total checks).\n",
           iterations, (unsigned long long)iterations * 64 * 2);
}

int main(int argc, char** argv) {
    uint32_t fuzz_iterations = 100000; /* Default: 100,000 iterations */
    if (argc > 1) {
        fuzz_iterations = (uint32_t)strtoul(argv[1], NULL, 10);
    }

    printf("=====================================================\n");
    printf("  OctoPSSP Layer 2 (BITBOARDS) Unit & Fuzz Test      \n");
    printf("=====================================================\n");

    octopssp_init_bitboards();

    test_hardware_intrinsics();
    test_line_slicing();
    test_ray_attacks();
    test_pin_rays();
    test_fuzz_bitboard_slicing(fuzz_iterations);

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", 
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}

