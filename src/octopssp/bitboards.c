/* =========================================================================
 * src/octopssp/bitboards.c - Layer 2: BITBOARDS & LINE-SLICING
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "bitboards.h"
#include "macro_utils.h"
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------
 * 64-BYTE CACHE-LINE ALIGNED ROTATED SLICING SHIFT & MASK TABLES
 * ------------------------------------------------------------------------- */
alignas(64) const uint8_t file_shr[64] = {
    0, 8, 16, 24, 32, 40, 48, 56,
    0, 8, 16, 24, 32, 40, 48, 56,
    0, 8, 16, 24, 32, 40, 48, 56,
    0, 8, 16, 24, 32, 40, 48, 56,
    0, 8, 16, 24, 32, 40, 48, 56,
    0, 8, 16, 24, 32, 40, 48, 56,
    0, 8, 16, 24, 32, 40, 48, 56,
    0, 8, 16, 24, 32, 40, 48, 56
};

alignas(64) const uint8_t a1h8_shr[64] = {
    28, 21, 15, 10,  6,  3,  1,  0,
    36, 28, 21, 15, 10,  6,  3,  1,
    43, 36, 28, 21, 15, 10,  6,  3,
    49, 43, 36, 28, 21, 15, 10,  6,
    54, 49, 43, 36, 28, 21, 15, 10,
    58, 54, 49, 43, 36, 28, 21, 15,
    61, 58, 54, 49, 43, 36, 28, 21,
    63, 61, 58, 54, 49, 43, 36, 28
};

alignas(64) const uint8_t a1h8_mask[64] = {
    0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07, 0x03, 0x01,
    0x7f, 0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07, 0x03,
    0x3f, 0x7f, 0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07,
    0x1f, 0x3f, 0x7f, 0xff, 0x7f, 0x3f, 0x1f, 0x0f,
    0x0f, 0x1f, 0x3f, 0x7f, 0xff, 0x7f, 0x3f, 0x1f,
    0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff, 0x7f, 0x3f,
    0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff, 0x7f,
    0x01, 0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff
};

alignas(64) const uint8_t a8h1_shr[64] = {
     0,  1,  3,  6, 10, 15, 21, 28,
     1,  3,  6, 10, 15, 21, 28, 36,
     3,  6, 10, 15, 21, 28, 36, 43,
     6, 10, 15, 21, 28, 36, 43, 49,
    10, 15, 21, 28, 36, 43, 49, 54,
    15, 21, 28, 36, 43, 49, 54, 58,
    21, 28, 36, 43, 49, 54, 58, 61,
    28, 36, 43, 49, 54, 58, 61, 63
};

alignas(64) const uint8_t a8h1_mask[64] = {
    0x01, 0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff,
    0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff, 0x7f,
    0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff, 0x7f, 0x3f,
    0x0f, 0x1f, 0x3f, 0x7f, 0xff, 0x7f, 0x3f, 0x1f,
    0x1f, 0x3f, 0x7f, 0xff, 0x7f, 0x3f, 0x1f, 0x0f,
    0x3f, 0x7f, 0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07,
    0x7f, 0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07, 0x03,
    0xff, 0x7f, 0x3f, 0x1f, 0x0f, 0x07, 0x03, 0x01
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
    0x0000000010000000ULL, 0x0000000000200000ULL, 0x0000000000008000ULL, 0x0000000000000400ULL,
    0x0000000000000040ULL, 0x0000000000000008ULL, 0x0000000000000002ULL, 0x0000000000000001ULL,
    0x0000001000000000ULL, 0x0000000020000000ULL, 0x0000000000400000ULL, 0x0000000000010000ULL,
    0x0000000000000800ULL, 0x0000000000000080ULL, 0x0000000000000010ULL, 0x0000000000000004ULL,
    0x0000080000000000ULL, 0x0000002000000000ULL, 0x0000000040000000ULL, 0x0000000000800000ULL,
    0x0000000000020000ULL, 0x0000000000001000ULL, 0x0000000000000100ULL, 0x0000000000000020ULL,
    0x0002000000000000ULL, 0x0000100000000000ULL, 0x0000004000000000ULL, 0x0000000080000000ULL,
    0x0000000001000000ULL, 0x0000000000040000ULL, 0x0000000000002000ULL, 0x0000000000000200ULL,
    0x0040000000000000ULL, 0x0004000000000000ULL, 0x0000200000000000ULL, 0x0000008000000000ULL,
    0x0000000100000000ULL, 0x0000000002000000ULL, 0x0000000000080000ULL, 0x0000000000004000ULL,
    0x0400000000000000ULL, 0x0080000000000000ULL, 0x0008000000000000ULL, 0x0000400000000000ULL,
    0x0000010000000000ULL, 0x0000000200000000ULL, 0x0000000004000000ULL, 0x0000000000100000ULL,
    0x2000000000000000ULL, 0x0800000000000000ULL, 0x0100000000000000ULL, 0x0010000000000000ULL,
    0x0000800000000000ULL, 0x0000020000000000ULL, 0x0000000400000000ULL, 0x0000000008000000ULL,
    0x8000000000000000ULL, 0x4000000000000000ULL, 0x1000000000000000ULL, 0x0200000000000000ULL,
    0x0020000000000000ULL, 0x0001000000000000ULL, 0x0000040000000000ULL, 0x0000000800000000ULL
};

alignas(64) const bitboard_t a8h1_lomask[64] = {
    0x0000000000000001ULL, 0x0000000000000002ULL, 0x0000000000000008ULL, 0x0000000000000040ULL,
    0x0000000000000400ULL, 0x0000000000008000ULL, 0x0000000000200000ULL, 0x0000000010000000ULL,
    0x0000000000000004ULL, 0x0000000000000010ULL, 0x0000000000000080ULL, 0x0000000000000800ULL,
    0x0000000000010000ULL, 0x0000000000400000ULL, 0x0000000020000000ULL, 0x0000001000000000ULL,
    0x0000000000000020ULL, 0x0000000000000100ULL, 0x0000000000001000ULL, 0x0000000000020000ULL,
    0x0000000000800000ULL, 0x0000000040000000ULL, 0x0000002000000000ULL, 0x0000080000000000ULL,
    0x0000000000000200ULL, 0x0000000000002000ULL, 0x0000000000040000ULL, 0x0000000001000000ULL,
    0x0000000080000000ULL, 0x0000004000000000ULL, 0x0000100000000000ULL, 0x0002000000000000ULL,
    0x0000000000004000ULL, 0x0000000000080000ULL, 0x0000000002000000ULL, 0x0000000100000000ULL,
    0x0000008000000000ULL, 0x0000200000000000ULL, 0x0004000000000000ULL, 0x0040000000000000ULL,
    0x0000000000100000ULL, 0x0000000004000000ULL, 0x0000000200000000ULL, 0x0000010000000000ULL,
    0x0000400000000000ULL, 0x0008000000000000ULL, 0x0080000000000000ULL, 0x0400000000000000ULL,
    0x0000000008000000ULL, 0x0000000400000000ULL, 0x0000020000000000ULL, 0x0000800000000000ULL,
    0x0010000000000000ULL, 0x0100000000000000ULL, 0x0800000000000000ULL, 0x2000000000000000ULL,
    0x0000000800000000ULL, 0x0000040000000000ULL, 0x0001000000000000ULL, 0x0020000000000000ULL,
    0x0200000000000000ULL, 0x1000000000000000ULL, 0x4000000000000000ULL, 0x8000000000000000ULL
};

/* -------------------------------------------------------------------------
 * STATIC PRECOMPUTED RAY BETWEEN MATRIX & ATTACK ARRAYS
 * ------------------------------------------------------------------------- */
alignas(64) bitboard_t ray_between[64][64];
alignas(64) bitboard_t knight_attacks[64];
alignas(64) bitboard_t king_attacks[64];
alignas(64) bitboard_t pawn_attacks_white[64];
alignas(64) bitboard_t pawn_attacks_black[64];
alignas(64) bitboard_t rank_attacks[256][64];
alignas(64) bitboard_t file_attacks[256][64];
alignas(64) bitboard_t a1h8_attacks[256][64];
alignas(64) bitboard_t a8h1_attacks[256][64];

static const int diag_lengths[15] = {1, 2, 3, 4, 5, 6, 7, 8, 7, 6, 5, 4, 3, 2, 1};

/* Helper to compute ray between two aligned squares */
static bitboard_t compute_ray_between(int sq1, int sq2) {
    int r1 = sq1 / 8, f1 = sq1 % 8;
    int r2 = sq2 / 8, f2 = sq2 % 8;
    int r_diff = r2 - r1;
    int f_diff = f2 - f1;

    /* If not aligned along a rank, file, or diagonal, return 0ULL */
    if (r1 != r2 && f1 != f2 && abs(r_diff) != abs(f_diff)) {
        return 0ULL;
    }

    int dr = (r_diff > 0) - (r_diff < 0);
    int df = (f_diff > 0) - (f_diff < 0);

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

        /* Pawns: White & Black */
        bitboard_t wp = 0ULL, bp = 0ULL;
        if (r < 7 && f > 0) wp |= (1ULL << ((r + 1) * 8 + (f - 1)));
        if (r < 7 && f < 7) wp |= (1ULL << ((r + 1) * 8 + (f + 1)));
        if (r > 0 && f > 0) bp |= (1ULL << ((r - 1) * 8 + (f - 1)));
        if (r > 0 && f < 7) bp |= (1ULL << ((r - 1) * 8 + (f + 1)));

        pawn_attacks_white[sq] = wp;
        pawn_attacks_black[sq] = bp;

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
            int r = sq / 8, f = sq % 8;

            /* Rank attacks */
            bitboard_t r_att = 0ULL;
            for (int nf = f + 1; nf < 8; nf++) {
                r_att |= (1ULL << nf);
                if (occ & (1 << nf)) break;
            }
            for (int nf = f - 1; nf >= 0; nf--) {
                r_att |= (1ULL << nf);
                if (occ & (1 << nf)) break;
            }
            rank_attacks[occ][sq] = (r_att << (r * 8));

            /* File attacks */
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

            /* A1H8 attacks */
            int d1 = r - f + 7;
            int min_r1 = (d1 > 7) ? (d1 - 7) : 0;
            int min_f1 = (7 > d1) ? (7 - d1) : 0;
            int step1 = r - min_r1;
            int length1 = diag_lengths[d1];
            bitboard_t a1h8_att = 0ULL;
            for (int s = step1 + 1; s < length1; s++) {
                int cr = min_r1 + s;
                int cf = min_f1 + s;
                a1h8_att |= (1ULL << (cr * 8 + cf));
                if (occ & (1 << s)) break;
            }
            for (int s = step1 - 1; s >= 0; s--) {
                int cr = min_r1 + s;
                int cf = min_f1 + s;
                a1h8_att |= (1ULL << (cr * 8 + cf));
                if (occ & (1 << s)) break;
            }
            a1h8_attacks[occ][sq] = a1h8_att;

            /* A8H1 attacks */
            int d2 = r + f;
            int min_r2 = (d2 > 7) ? (d2 - 7) : 0;
            int max_f2 = (d2 < 7) ? d2 : 7;
            int step2 = r - min_r2;
            int length2 = diag_lengths[d2];
            bitboard_t a8h1_att = 0ULL;
            for (int s = step2 + 1; s < length2; s++) {
                int cr = min_r2 + s;
                int cf = max_f2 - s;
                a8h1_att |= (1ULL << (cr * 8 + cf));
                if (occ & (1 << s)) break;
            }
            for (int s = step2 - 1; s >= 0; s--) {
                int cr = min_r2 + s;
                int cf = max_f2 - s;
                a8h1_att |= (1ULL << (cr * 8 + cf));
                if (occ & (1 << s)) break;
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
/* PERSPECTIVE-SPLIT PIN INITIALIZERS (Compiled via pinrays_tmpl.h) */
/* ========================================================================= */

/* 1. Compile White Specialization */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black
#include "pinrays_tmpl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

/* 2. Compile Black Specialization */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white
#include "pinrays_tmpl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR
