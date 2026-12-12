/* =========================================================================
 * src/octopssp/bitboards.c - Layer 2: BITBOARDS & LINE-SLICING
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "bitboards.h"
#include "macro_utils.h"
#include <stdalign.h>
#include <stdlib.h>

/* -------------------------------------------------------------------------
 * 64-BYTE CACHE-LINE ALIGNED ROTATED SLICING SHIFT & MASK TABLES
 * ------------------------------------------------------------------------- */
alignas(64) const uint8_t file_shr[64] = {
    56, 48, 40, 32, 24, 16, 8, 0,
    56, 48, 40, 32, 24, 16, 8, 0,
    56, 48, 40, 32, 24, 16, 8, 0,
    56, 48, 40, 32, 24, 16, 8, 0,
    56, 48, 40, 32, 24, 16, 8, 0,
    56, 48, 40, 32, 24, 16, 8, 0,
    56, 48, 40, 32, 24, 16, 8, 0,
    56, 48, 40, 32, 24, 16, 8, 0
};

alignas(64) const uint8_t a1h8_shr[64] = {
     0,  8, 16, 24, 32, 40, 48, 56,
    56,  0,  8, 16, 24, 32, 40, 48,
    48, 56,  0,  8, 16, 24, 32, 40,
    40, 48, 56,  0,  8, 16, 24, 32,
    32, 40, 48, 56,  0,  8, 16, 24,
    24, 32, 40, 48, 56,  0,  8, 16,
    16, 24, 32, 40, 48, 56,  0,  8,
     8, 16, 24, 32, 40, 48, 56,  0
};

alignas(64) const uint8_t a1h8_mask[64] = {
    0x01, 0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff,
    0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff, 0x7f,
    0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff, 0x7f, 0x3f,
    0x0f, 0x1f, 0x3f, 0x7f, 0xff, 0x7f, 0x3f, 0x1f,
    0x1f, 0x3f, 0x7f, 0xff, 0x7f, 0x3f, 0x1f, 0x0f,
    0x3f, 0x7f, 0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07,
    0x7f, 0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07, 0x03,
    0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07, 0x03, 0x01
};

alignas(64) const uint8_t a8h1_shr[64] = {
     8, 16, 24, 32, 40, 48, 56,  0,
    16, 24, 32, 40, 48, 56,  0,  8,
    24, 32, 40, 48, 56,  0,  8, 16,
    32, 40, 48, 56,  0,  8, 16, 24,
    40, 48, 56,  0,  8, 16, 24, 32,
    48, 56,  0,  8, 16, 24, 32, 40,
    56,  0,  8, 16, 24, 32, 40, 48,
     0,  8, 16, 24, 32, 40, 48, 56
};

alignas(64) const uint8_t a8h1_mask[64] = {
    0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07, 0x03, 0x01,
    0x7f, 0x3f, 0x1f, 0x0f, 0x07, 0x03, 0x01, 0x03,
    0x3f, 0x1f, 0x0f, 0x07, 0x03, 0x01, 0x03, 0x07,
    0x1f, 0x0f, 0x07, 0x03, 0x01, 0x03, 0x07, 0x0f,
    0x0f, 0x07, 0x03, 0x01, 0x03, 0x07, 0x0f, 0x1f,
    0x07, 0x03, 0x01, 0x03, 0x07, 0x0f, 0x1f, 0x3f,
    0x03, 0x01, 0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f,
    0x01, 0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff
};

/* -------------------------------------------------------------------------
 * ROTATED BITBOARD XOR UPDATE MASKS (file_lomask, a1h8_lomask, a8h1_lomask)
 * ------------------------------------------------------------------------- */
alignas(64) const bitboard_t file_lomask[64] = {
    0x0000000000000001ULL, 0x0000000000000100ULL, 0x0000000000010000ULL, 0x0000000001000000ULL,
    0x0000000100000000ULL, 0x0000010000000000ULL, 0x0001000000000000ULL, 0x0100000000000000ULL,
    0x0000000000000002ULL, 0x0000000000000200ULL, 0x0000000000020000ULL, 0x0000000002000000ULL,
    0x0000000200000000ULL, 0x0000020000000000ULL, 0x0002000000000000ULL, 0x0200000000000000ULL,
    0x0000000000000004ULL, 0x0000000000000400ULL, 0x0000000000040000ULL, 0x0000000004000000ULL,
    0x0000000400000000ULL, 0x0000040000000000ULL, 0x0004000000000000ULL, 0x0400000000000000ULL,
    0x0000000000000008ULL, 0x0000000000000800ULL, 0x0000000000080000ULL, 0x0000000008000000ULL,
    0x0000000800000000ULL, 0x0000080000000000ULL, 0x0008000000000000ULL, 0x0800000000000000ULL,
    0x0000000000000010ULL, 0x0000000000001000ULL, 0x0000000000100000ULL, 0x0000000010000000ULL,
    0x0000001000000000ULL, 0x0000100000000000ULL, 0x0010000000000000ULL, 0x1000000000000000ULL,
    0x0000000000000020ULL, 0x0000000000002000ULL, 0x0000000000200000ULL, 0x0000000020000000ULL,
    0x0000002000000000ULL, 0x0000200000000000ULL, 0x0020000000000000ULL, 0x2000000000000000ULL,
    0x0000000000000040ULL, 0x0000000000004000ULL, 0x0000000000400000ULL, 0x0000000040000000ULL,
    0x0000004000000000ULL, 0x0000400000000000ULL, 0x0040000000000000ULL, 0x4000000000000000ULL,
    0x0000000000000080ULL, 0x0000000000008000ULL, 0x0000000000800000ULL, 0x0000000080000000ULL,
    0x0000008000000000ULL, 0x0000800000000000ULL, 0x0080000000000000ULL, 0x8000000000000000ULL
};

alignas(64) const bitboard_t a1h8_lomask[64] = {
    0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL,
    0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL,
    0x0000000000000002ULL, 0x0000000000000002ULL, 0x0000000000000002ULL, 0x0000000000000002ULL,
    0x0000000000000002ULL, 0x0000000000000002ULL, 0x0000000000000002ULL, 0x0000000000000002ULL,
    0x0000000000000004ULL, 0x0000000000000004ULL, 0x0000000000000004ULL, 0x0000000000000004ULL,
    0x0000000000000004ULL, 0x0000000000000004ULL, 0x0000000000000004ULL, 0x0000000000000004ULL,
    0x0000000000000008ULL, 0x0000000000000008ULL, 0x0000000000000008ULL, 0x0000000000000008ULL,
    0x0000000000000008ULL, 0x0000000000000008ULL, 0x0000000000000008ULL, 0x0000000000000008ULL,
    0x0000000000000010ULL, 0x0000000000000010ULL, 0x0000000000000010ULL, 0x0000000000000010ULL,
    0x0000000000000010ULL, 0x0000000000000010ULL, 0x0000000000000010ULL, 0x0000000000000010ULL,
    0x0000000000000020ULL, 0x0000000000000020ULL, 0x0000000000000020ULL, 0x0000000000000020ULL,
    0x0000000000000020ULL, 0x0000000000000020ULL, 0x0000000000000020ULL, 0x0000000000000020ULL,
    0x0000000000000040ULL, 0x0000000000000040ULL, 0x0000000000000040ULL, 0x0000000000000040ULL,
    0x0000000000000040ULL, 0x0000000000000040ULL, 0x0000000000000040ULL, 0x0000000000000040ULL,
    0x0000000000000080ULL, 0x0000000000000080ULL, 0x0000000000000080ULL, 0x0000000000000080ULL,
    0x0000000000000080ULL, 0x0000000000000080ULL, 0x0000000000000080ULL, 0x0000000000000080ULL
};

alignas(64) const bitboard_t a8h1_lomask[64] = {
    0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL,
    0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL, 0x0000000000000001ULL,
    0x0000000000000002ULL, 0x0000000000000002ULL, 0x0000000000000002ULL, 0x0000000000000002ULL,
    0x0000000000000002ULL, 0x0000000000000002ULL, 0x0000000000000002ULL, 0x0000000000000002ULL,
    0x0000000000000004ULL, 0x0000000000000004ULL, 0x0000000000000004ULL, 0x0000000000000004ULL,
    0x0000000000000004ULL, 0x0000000000000004ULL, 0x0000000000000004ULL, 0x0000000000000004ULL,
    0x0000000000000008ULL, 0x0000000000000008ULL, 0x0000000000000008ULL, 0x0000000000000008ULL,
    0x0000000000000008ULL, 0x0000000000000008ULL, 0x0000000000000008ULL, 0x0000000000000008ULL,
    0x0000000000000010ULL, 0x0000000000000010ULL, 0x0000000000000010ULL, 0x0000000000000010ULL,
    0x0000000000000010ULL, 0x0000000000000010ULL, 0x0000000000000010ULL, 0x0000000000000010ULL,
    0x0000000000000020ULL, 0x0000000000000020ULL, 0x0000000000000020ULL, 0x0000000000000020ULL,
    0x0000000000000020ULL, 0x0000000000000020ULL, 0x0000000000000020ULL, 0x0000000000000020ULL,
    0x0000000000000040ULL, 0x0000000000000040ULL, 0x0000000000000040ULL, 0x0000000000000040ULL,
    0x0000000000000040ULL, 0x0000000000000040ULL, 0x0000000000000040ULL, 0x0000000000000040ULL,
    0x0000000000000080ULL, 0x0000000000000080ULL, 0x0000000000000080ULL, 0x0000000000000080ULL,
    0x0000000000000080ULL, 0x0000000000000080ULL, 0x0000000000000080ULL, 0x0000000000000080ULL
};

/* -------------------------------------------------------------------------
 * STATIC PRECOMPUTED RAY BETWEEN MATRIX & ATTACK ARRAYS
 * ------------------------------------------------------------------------- */
alignas(64) bitboard_t ray_between[64][64];

alignas(64) bitboard_t knight_attacks[64];
alignas(64) bitboard_t king_attacks[64];
alignas(64) bitboard_t pawn_attacks[2][64];

alignas(64) bitboard_t rank_attacks[256][64];
alignas(64) bitboard_t file_attacks[256][64];
alignas(64) bitboard_t a1h8_attacks[256][64];
alignas(64) bitboard_t a8h1_attacks[256][64];

/* Helper to compute ray between two aligned squares */
static bitboard_t compute_ray_between(int sq1, int sq2) {
    int r1 = sq1 / 8, f1 = sq1 % 8;
    int r2 = sq2 / 8, f2 = sq2 % 8;
    int dr = (r2 > r1) - (r2 < r1);
    int df = (f2 > f1) - (f2 < f1);

    if (dr != 0 && df != 0 && abs(dr) != abs(df)) return 0ULL;
    if (dr == 0 && df == 0) return 0ULL;

    bitboard_t ray = 0ULL;
    int curr_r = r1 + dr;
    int curr_f = f1 + df;

    while (curr_r != r2 || curr_f != f2) {
        ray |= (1ULL << (curr_r * 8 + curr_f));
        curr_r += dr;
        curr_f += df;
    }
    return ray;
}

/* Initialize Non-Slider Attacks & Ray Between */
static void init_non_sliders(void) {
    for (int sq = 0; sq < 64; sq++) {
        int r = sq / 8, f = sq % 8;

        /* Knights */
        bitboard_t k_bb = 0ULL;
        int k_moves[8][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
        for (int i = 0; i < 8; i++) {
            int nr = r + k_moves[i][0], nf = f + k_moves[i][1];
            if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) k_bb |= (1ULL << (nr * 8 + nf));
        }
        knight_attacks[sq] = k_bb;

        /* Kings */
        bitboard_t kg_bb = 0ULL;
        int kg_moves[8][2] = {{-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1}};
        for (int i = 0; i < 8; i++) {
            int nr = r + kg_moves[i][0], nf = f + kg_moves[i][1];
            if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) kg_bb |= (1ULL << (nr * 8 + nf));
        }
        king_attacks[sq] = kg_bb;

        /* Pawns: White (0) & Black (1) */
        bitboard_t wp = 0ULL, bp = 0ULL;
        if (r < 7 && f > 0) wp |= (1ULL << ((r + 1) * 8 + (f - 1)));
        if (r < 7 && f < 7) wp |= (1ULL << ((r + 1) * 8 + (f + 1)));
        if (r > 0 && f > 0) bp |= (1ULL << ((r - 1) * 8 + (f - 1)));
        if (r > 0 && f < 7) bp |= (1ULL << ((r - 1) * 8 + (f + 1)));
        pawn_attacks[COLOR_WHITE][sq] = wp;
        pawn_attacks[COLOR_BLACK][sq] = bp;

        /* Precompute Ray Between */
        for (int sq2 = 0; sq2 < 64; sq2++) {
            ray_between[sq][sq2] = compute_ray_between(sq, sq2);
        }
    }
}

/* Initialize 8-Bit Rotated Line Attack Matrices */
static void init_slider_attacks(void) {
    for (int occ = 0; occ < 256; occ++) {
        for (int sq = 0; sq < 64; sq++) {
            int rank_idx = sq % 8;
            bitboard_t r_att = 0ULL;
            for (int f = rank_idx + 1; f < 8; f++) {
                r_att |= (1ULL << f);
                if (occ & (1 << f)) break;
            }
            for (int f = rank_idx - 1; f >= 0; f--) {
                r_att |= (1ULL << f);
                if (occ & (1 << f)) break;
            }
            rank_attacks[occ][sq] = r_att;

            /* File, A1H8, and A8H1 attack projections */
            int r = sq / 8, f = sq % 8;

            bitboard_t file_att = 0ULL;
            for (int nr = r + 1; nr < 8; nr++) {
                file_att |= (1ULL << (nr * 8 + f));
                if (occ & (1 << nr)) break;
            }
            for (int nr = r - 1; nr >= 0; nr--) {
                file_att |= (1ULL << (nr * 8 + f));
                if (occ & (1 << nr)) break;
            }
            file_attacks[occ][sq] = file_att;

            bitboard_t a1h8_att = 0ULL;
            for (int step = 1; r + step < 8 && f + step < 8; step++) {
                a1h8_att |= (1ULL << ((r + step) * 8 + (f + step)));
                if (occ & (1 << step)) break;
            }
            for (int step = 1; r - step >= 0 && f - step >= 0; step--) {
                a1h8_att |= (1ULL << ((r - step) * 8 + (f - step)));
                if (occ & (1 << step)) break;
            }
            a1h8_attacks[occ][sq] = a1h8_att;

            bitboard_t a8h1_att = 0ULL;
            for (int step = 1; r + step < 8 && f - step >= 0; step++) {
                a8h1_att |= (1ULL << ((r + step) * 8 + (f - step)));
                if (occ & (1 << step)) break;
            }
            for (int step = 1; r - step >= 0 && f + step < 8; step--) {
                a8h1_att |= (1ULL << ((r - step) * 8 + (f + step)));
                if (occ & (1 << step)) break;
            }
            a8h1_attacks[occ][sq] = a8h1_att;
        }
    }
}

/* Master Bitboard Substrate Initializer */
void octopssp_init_bitboards(void) {
    init_non_sliders();
    init_slider_attacks();
}

/* ========================================================================= */
/* PERSPECTIVE-SPLIT PIN INITIALIZERS (Compiled via bitboards_impl.h)       */
/* ========================================================================= */

/* 1. Compile White Specialization */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black
#include "pinrays.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

/* 2. Compile Black Specialization */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white
#include "pinrays.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

