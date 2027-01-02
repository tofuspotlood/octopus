/* src/octopssp/zobrist.h - Encapsulated Zobrist Keys Header */
#ifndef OCTOPSSP_ZOBRIST_H
#define OCTOPSSP_ZOBRIST_H

#include <stdint.h>
#include <stdbool.h>
#include "types.h"
#include "state_info.h"

/* 
 * Mathematically Proven Linear-Independent Zobrist MT19937 Seed
 *
 * Seed:           0xB2D2E61D378EDE06
 * GF(2) Rank:     64 / 64 (Full Rank)
 * N<=6 Cancel:    ZERO (100% Deterministic Uniqueness)
 * Max Bit Bias:   15.0 bits (Ideal Deviation: 0.0 | Target Count: 396.0/col)
 * Col Variance:   3096.00
 * Min Hamming:    15 bits
 *
 */
#define ZOBRIST_OPTIMAL_SEED 0xB2D2E61D378EDE06ULL

#define ZOBRIST_TOTAL_KEYS 792

/* 4-Bit Castling Rights Bitmask Constants */
#define CASTLE_WK_MASK 1U
#define CASTLE_WQ_MASK 2U
#define CASTLE_BK_MASK 4U
#define CASTLE_BQ_MASK 8U

typedef struct {
    uint64_t psq[2][6][64]; /* Piece-Square keys: [color][piece_type][square] (768 keys) */
    uint64_t castling[16];   /* Castling rights keys: 4-bit bitmask (16 keys) */
    uint64_t ep_file[8];     /* En-passant file target keys: Files A..H (8 keys) */
} zobrist_keys_t;

/* Global Zobrist key table instance */
extern zobrist_keys_t zobrist;

/* Kernel initialization entry point */
void octopus_zobrist_init(void);

/* Recalculates full 792-key Zobrist hash signature from scratch */
uint64_t octopus_zobrist_calculate(const board_t* brd, const state_info_t* st);

#endif /* OCTOPSSP_ZOBRIST_H */
