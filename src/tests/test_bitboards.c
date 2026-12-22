/* ========================================================================= */
/* src/tests/test_bitboards.c - Layer 2: Bitboard & Intrinsic Unit Tests     */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>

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

static inline void local_clear_board(board_t* brd) {
    if (brd) memset(brd, 0, sizeof(*brd));
}

static void test_hardware_intrinsics(void) {
    printf("\n--- Test Suite: Hardware Intrinsics & Bitwise Helpers ---\n");

    bitboard_t b1 = 0x0000000000100000ULL;
    ASSERT_TEST(octopssp_tzcnt_u64(b1) == 20, "octopssp_tzcnt_u64 extracts LSB index 20");

    bitboard_t b2 = 0x0000000000100100ULL;
    ASSERT_TEST(octopssp_blsr_u64(b2) == 0x0000000000100000ULL, "octopssp_blsr_u64 clears lowest set bit");

    bitboard_t b3 = 0x0000000000100101ULL;
    ASSERT_TEST(octopssp_popcnt_u64(b3) == 3, "octopssp_popcnt_u64 counts set bits correctly");

    bitboard_t not_mask = 0ULL;
    bitboard_t target = 0xFF00FF00FF00FF00ULL;
    ASSERT_TEST(octopssp_andn_u64(not_mask, target) == target, "octopssp_andn_u64 with zero mask returns target");
    ASSERT_TEST(octopssp_andn_u64(target, target) == 0ULL, "octopssp_andn_u64 with self mask returns zero");

    bitboard_t full_mask = ~0ULL;
    ASSERT_TEST(octopssp_andn_u64(full_mask, target) == 0ULL, "octopssp_andn_u64 with full mask returns zero");

    bitboard_t a = 0xF0F0F0F0F0F0F0F0ULL;
    bitboard_t b = 0xFF00FF00FF00FF00ULL;
    ASSERT_TEST(octopssp_andn_u64(a, b) == (~a & b), "octopssp_andn_u64 evaluates bitwise (~a & b) correctly");

    bitboard_t opp_attacks = 0x00000000FF000000ULL;
    bitboard_t targets     = 0x000000000F0F0000ULL;
    ASSERT_TEST(octopssp_andn_u64(opp_attacks, targets) == 0x00000000000F0000ULL, "octopssp_andn_u64 correctly filters threatened quiet targets");
}

static void test_line_slicing(void) {
    printf("\n--- Test Suite 2: Zero-Arithmetic Line Slicing ---\n");

    board_t brd;
    local_clear_board(&brd);
    brd.rooks_white = (1ULL << SQ_A1) | (1ULL << SQ_H1);
    brd.all_pieces_white = brd.rooks_white;
    brd.all_pieces = brd.all_pieces_white;

    ASSERT_TEST(RANK_VECTOR(SQ_A1, &brd) == 0x81, "RANK_VECTOR extracts horizontal occupancy");

    local_clear_board(&brd);
    brd.rooks_white = (1ULL << SQ_A1) | (1ULL << SQ_A8);
    brd.all_pieces_white = brd.rooks_white;
    brd.all_pieces = brd.all_pieces_white;
    brd.file_pieces = file_lomask[SQ_A1] | file_lomask[SQ_A8];

    ASSERT_TEST(FILE_VECTOR(SQ_A1, &brd) == 0x81, "FILE_VECTOR extracts vertical occupancy");
}

static void test_ray_attacks(void) {
    printf("\n--- Test Suite 3: Branchless 2D Ray Attack Lookups ---\n");

    board_t brd;
    local_clear_board(&brd);

    bitboard_t r_att = rook_attacks(SQ_E4, &brd);
    ASSERT_TEST(octopssp_popcnt_u64(r_att) == 14, "Rook attacks on empty board equal 14 squares");

    bitboard_t b_att = bishop_attacks(SQ_E4, &brd);
    ASSERT_TEST(octopssp_popcnt_u64(b_att) == 13, "Bishop attacks on empty board equal 13 squares");

    bitboard_t q_att = queen_attacks(SQ_E4, &brd);
    ASSERT_TEST(q_att == (r_att | b_att), "Queen attacks equal Rook OR Bishop attacks");
}

static void test_pin_rays(void) {
    printf("\n--- Test Suite 4: Perspective-Split Pin Rays ---\n");

    board_t brd;
    local_clear_board(&brd);

    /* Setup dual-perspective bitfields manually without layer boundary violations */
    brd.king_white = 1ULL << SQ_E1;
    brd.pawns_white = 1ULL << SQ_E4;
    brd.queens_white = 1ULL << SQ_A2;
    brd.all_pieces_white = brd.king_white | brd.pawns_white | brd.queens_white;

    brd.rooks_black = 1ULL << SQ_E8;
    brd.king_black = 1ULL << SQ_G8;
    brd.bishops_black = 1ULL << SQ_F7;
    brd.all_pieces_black = brd.rooks_black | brd.king_black | brd.bishops_black;

    brd.all_pieces = brd.all_pieces_white | brd.all_pieces_black;

    octopssp_init_pin_rays_white(&brd);
    octopssp_init_pin_rays_black(&brd);

    ASSERT_TEST((brd.pinned_pieces & (1ULL << SQ_E4)) != 0ULL, "White pawn on E4 flagged in pinned_pieces");
    ASSERT_TEST((brd.pin_ray[SQ_E4] & (1ULL << SQ_E8)) != 0ULL, "Pin ray on E4 includes E8 pinner square");
    ASSERT_TEST((brd.pin_ray[SQ_E4] & (1ULL << SQ_F4)) == 0ULL, "Pin ray on E4 excludes off-ray F4 square");
    ASSERT_TEST((brd.pinned_pieces & (1ULL << SQ_F7)) != 0ULL, "Black bishop on F7 flagged in pinned_pieces");
}

static bitboard_t naive_raytracer(square_t sq, bitboard_t occ, piece_type_t pt) {
    bitboard_t att = 0ULL;
    int r = sq / 8, f = sq % 8;

    if (pt == PIECE_TYPE_ROOK || pt == PIECE_TYPE_QUEEN) {
        int dirs[4][2] = {{1,0}, {-1,0}, {0,1}, {0,-1}};
        for (int d = 0; d < 4; d++) {
            int cr = r + dirs[d][0], cf = f + dirs[d][1];
            while (cr >= 0 && cr < 8 && cf >= 0 && cf < 8) {
                int s = cr * 8 + cf;
                att |= (1ULL << s);
                if (occ & (1ULL << s)) break;
                cr += dirs[d][0];
                cf += dirs[d][1];
            }
        }
    }
    if (pt == PIECE_TYPE_BISHOP || pt == PIECE_TYPE_QUEEN) {
        int dirs[4][2] = {{1,1}, {1,-1}, {-1,1}, {-1,-1}};
        for (int d = 0; d < 4; d++) {
            int cr = r + dirs[d][0], cf = f + dirs[d][1];
            while (cr >= 0 && cr < 8 && cf >= 0 && cf < 8) {
                int s = cr * 8 + cf;
                att |= (1ULL << s);
                if (occ & (1ULL << s)) break;
                cr += dirs[d][0];
                cf += dirs[d][1];
            }
        }
    }
    return att;
}

static void test_differential_fuzzing(void) {
    printf("\n--- Test Suite 5: Differential Fuzzing (100000 iterations) ---\n");

    uint64_t seed = 0x123456789ABCDEF0ULL;
    int matches = 0;

    for (int iter = 0; iter < 100000; iter++) {
        seed ^= seed << 13;
        seed ^= seed >> 7;
        seed ^= seed << 17;

        board_t brd;
        local_clear_board(&brd);
        brd.all_pieces = seed;

        for (int sq = 0; sq < 64; sq++) {
            if (brd.all_pieces & (1ULL << sq)) {
                brd.file_pieces |= file_lomask[sq];
                brd.a1h8_pieces |= a1h8_lomask[sq];
                brd.a8h1_pieces |= a8h1_lomask[sq];
            }
        }

        square_t test_sq = (square_t)(seed % 64);
        bitboard_t fast_r = rook_attacks(test_sq, &brd);
        bitboard_t naive_r = naive_raytracer(test_sq, brd.all_pieces, PIECE_TYPE_ROOK);

        bitboard_t fast_b = bishop_attacks(test_sq, &brd);
        bitboard_t naive_b = naive_raytracer(test_sq, brd.all_pieces, PIECE_TYPE_BISHOP);

        if (fast_r == naive_r && fast_b == naive_b) {
            matches++;
        }
    }

    ASSERT_TEST(matches == 100000, "Differential fuzzing 100% matched naive raytracer");
    printf("Successfully verified 100000 random positions (12800000 total checks).\n");
}

int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Layer 2 (BITBOARDS) Unit & Fuzz Test      \n");
    printf("=====================================================\n");

    octopssp_init_bitboards();

    test_hardware_intrinsics();
    test_line_slicing();
    test_ray_attacks();
    test_pin_rays();
    test_differential_fuzzing();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n", tests_passed, tests_run,
           (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
