/* =========================================================================
 * src/octopssp/bitboards.h - Layer 2: BITBOARDS & LINE-SLICING
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSSP_BITBOARDS_H
#define OCTOPSSP_BITBOARDS_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdalign.h>
#include <immintrin.h>

#if __has_include("types.h")
#include "types.h"
#elif __has_include("octopssp/include/types.h")
#include "octopssp/include/types.h"
#else
#include "../types.h"
#endif

/* External Shift and Mask Arrays for Rotated Line Slicing (64-Byte Aligned) */
extern alignas(64) const uint8_t file_shr[64];
extern alignas(64) const uint8_t a1h8_shr[64];
extern alignas(64) const uint8_t a1h8_mask[64];
extern alignas(64) const uint8_t a8h1_shr[64];
extern alignas(64) const uint8_t a8h1_mask[64];

/* External Precomputed Rotated Bitboard Update Masks (64-Byte Aligned) */
extern alignas(64) const bitboard_t file_lomask[64];
extern alignas(64) const bitboard_t a1h8_lomask[64];
extern alignas(64) const bitboard_t a8h1_lomask[64];

/* External Static Ray Lookups (64-Byte Aligned) */
extern alignas(64) bitboard_t ray_between[64][64];

/* External Precomputed 2D Attack Tables (64-Byte Aligned) */
extern alignas(64) bitboard_t rank_attacks[256][64];
extern alignas(64) bitboard_t file_attacks[256][64];
extern alignas(64) bitboard_t a1h8_attacks[256][64];
extern alignas(64) bitboard_t a8h1_attacks[256][64];
extern alignas(64) bitboard_t knight_attacks[64];
extern alignas(64) bitboard_t king_attacks[64];

/* Perspective-Split 1D Pawn Attack Tables (64-Byte Aligned) */
extern alignas(64) bitboard_t pawn_attacks_white[64];
extern alignas(64) bitboard_t pawn_attacks_black[64];

/* 64-Bit Hardware Intrinsic Wrappers & BMI1 / BMI2 Support */
static inline uint32_t octopssp_tzcnt_u64(bitboard_t b) {
    return (uint32_t)_tzcnt_u64(b);
}

static inline bitboard_t octopssp_blsr_u64(bitboard_t b) {
    return _blsr_u64(b);
}

static inline uint32_t octopssp_popcnt_u64(bitboard_t b) {
    return (uint32_t)_mm_popcnt_u64(b);
}

static inline int octopssp_bitcount_u64(bitboard_t b) {
    return (int)_mm_popcnt_u64(b);
}

static inline int octopssp_bsf_u64(bitboard_t b) {
    return (int)_tzcnt_u64(b);
}

static inline bitboard_t octopssp_andn_u64(bitboard_t not_mask, bitboard_t target) {
    return _andn_u64(not_mask, target);
}

#define LSB(b) ((b) & -(b))
#define CLR_LSB(b) ((b) = _blsr_u64(b))
#define ANDN(not_mask, target) octopssp_andn_u64((not_mask), (target))

/* Zero-Arithmetic Rotated Line-Slicing Macros */
#define RANK_VECTOR(a, b) (((b)->all_pieces >> ((a) & ~7)) & 0xff)
#define FILE_VECTOR(a, b) (((b)->file_pieces >> file_shr[(a)]) & 0xff)
#define A1H8_VECTOR(a, b) (((b)->a1h8_pieces >> a1h8_shr[(a)]) & a1h8_mask[(a)])
#define A8H1_VECTOR(a, b) (((b)->a8h1_pieces >> a8h1_shr[(a)]) & a8h1_mask[(a)])

/* Direct Branchless 2D Ray Attack Lookups */
#define GET_ROOK_ATTACKS(f, brd)   (rank_attacks[RANK_VECTOR(f, brd)][f] | file_attacks[FILE_VECTOR(f, brd)][f])
#define GET_BISHOP_ATTACKS(f, brd) (a1h8_attacks[A1H8_VECTOR(f, brd)][f] | a8h1_attacks[A8H1_VECTOR(f, brd)][f])
#define GET_QUEEN_ATTACKS(f, brd)  (GET_ROOK_ATTACKS(f, brd) | GET_BISHOP_ATTACKS(f, brd))

static inline bitboard_t rook_attacks(uint32_t sq, const board_t* brd) {
    return GET_ROOK_ATTACKS(sq, brd);
}

static inline bitboard_t bishop_attacks(uint32_t sq, const board_t* brd) {
    return GET_BISHOP_ATTACKS(sq, brd);
}

static inline bitboard_t queen_attacks(uint32_t sq, const board_t* brd) {
    return GET_QUEEN_ATTACKS(sq, brd);
}

/* Master Bitboard Initializer Declaration */
void octopssp_init_bitboards(void);

/* Perspective-Split Node Pin Initializers (Compiled via pinrays.h) */
void octopssp_init_pin_rays_white(board_t* brd);
void octopssp_init_pin_rays_black(board_t* brd);

#endif /* OCTOPSSP_BITBOARDS_H */
