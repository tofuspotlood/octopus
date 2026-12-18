/* src/octopssp/zobrist.h - Encapsulated Zobrist Keys Header */
#ifndef OCTOPSSP_ZOBRIST_H
#define OCTOPSSP_ZOBRIST_H

#include <stdint.h>
#include <stdbool.h>

/*
  Seed:           0x3020F425214D85F4
  Min Hamming:    17 bits
  Max Col Bias:   20.0 bits (ideal: 396.0)
  Col Variance:   7737.00
  3-Cycle Cancel: NO (Clean)
  4-Cycle Cancel: NO (Clean)
  Fitness Score:  -763.00
*/
#define ZOBRIST_OPTIMAL_SEED 0x3020F425214D85F4

#define ZOBRIST_TOTAL_KEYS 792

typedef struct {
    uint64_t psq[2][6][64]; /* Piece-Square keys: [color][piece_type][square] (768 keys) */
    uint64_t castling[16];   /* Castling rights keys: 4-bit bitmask (16 keys) */
    uint64_t ep_file[8];     /* En-passant file target keys: Files A..H (8 keys) */
} zobrist_keys_t;

/* Global Zobrist key table instance */
extern zobrist_keys_t zobrist;

/* Kernel initialization entry point */
void octopssp_zobrist_init(void);

#endif /* OCTOPSSP_ZOBRIST_H */
