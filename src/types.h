/* ============================================================================
 * Octopus Chess Engine Ecosystem - OctoPSSP Search Kernel
 * File: src/octopssp/types.h
 * Layer: Layer 1 (DATATYPES)
 * Baseline: Plain C11 (ISO/IEC 9899:2011)
 *
 * Description:
 *   Foundational Layer 1 header defining all core primitive type aliases,
 *   bit-packing constants, ply-indexed state tracking structures (StateInfo),
 *   deferred NNUE dirty piece logs (DirtyLog), perspective accumulators,
 *   search stack frames, and transposition table entry definitions.
 * ============================================================================
 */

#ifndef OCTOPSP_TYPES_H
#define OCTOPSP_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdalign.h>

/* ============================================================================
 * 1. CORE NUMERICAL & BOUND CONSTANTS
 * ============================================================================
 */

#define MAX_PLY          128
#define MAX_DEPTH        128
#define INF_SCORE        32000
#define MATE_SCORE       30000
#define MATE_BOUND       29000
#define DRAW_SCORE       0

#define NUM_GENERATORS   63
#define K_BUCKETS        8

/* ============================================================================
 * 2. PRIMITIVE TYPE ALIASES & ENUMERATIONS
 * ============================================================================
 */

/* 64-bit hardware bitboard representation */
typedef uint64_t bitboard_t;

/* Board side / player color representation */
typedef enum {
    COLOR_WHITE = 0,
    COLOR_BLACK = 1,
    COLOR_NONE  = 2
} color_t;

/* Square indices mapped 0 (A1) .. 63 (H8) */
typedef enum {
    SQ_A1 = 0,  SQ_B1, SQ_C1, SQ_D1, SQ_E1, SQ_F1, SQ_G1, SQ_H1,
    SQ_A2 = 8,  SQ_B2, SQ_C2, SQ_D2, SQ_E2, SQ_F2, SQ_G2, SQ_H2,
    SQ_A3 = 16, SQ_B3, SQ_C3, SQ_D3, SQ_E3, SQ_F3, SQ_G3, SQ_H3,
    SQ_A4 = 24, SQ_B4, SQ_C4, SQ_D4, SQ_E4, SQ_F4, SQ_G4, SQ_H4,
    SQ_A5 = 32, SQ_B5, SQ_C5, SQ_D5, SQ_E5, SQ_F5, SQ_G5, SQ_H5,
    SQ_A6 = 40, SQ_B6, SQ_C6, SQ_D6, SQ_E6, SQ_F6, SQ_G6, SQ_H6,
    SQ_A7 = 48, SQ_B7, SQ_C7, SQ_D7, SQ_E7, SQ_F7, SQ_G7, SQ_H7,
    SQ_A8 = 56, SQ_B8, SQ_C8, SQ_D8, SQ_E8, SQ_F8, SQ_G8, SQ_H8,
    SQ_NONE = 64
} square_t;

/* Piece type classifications */
typedef enum {
    PIECE_TYPE_NONE   = 0,
    PIECE_TYPE_PAWN   = 1,
    PIECE_TYPE_KNIGHT = 2,
    PIECE_TYPE_BISHOP = 3,
    PIECE_TYPE_ROOK   = 4,
    PIECE_TYPE_QUEEN  = 5,
    PIECE_TYPE_KING   = 6
} piece_type_t;

/* Piece identifiers combining type and color */
typedef enum {
    PIECE_NONE     = 0,
    PIECE_W_PAWN   = 1,
    PIECE_W_KNIGHT = 2,
    PIECE_W_BISHOP = 3,
    PIECE_W_ROOK   = 4,
    PIECE_W_QUEEN  = 5,
    PIECE_W_KING   = 6,
    PIECE_B_PAWN   = 7,
    PIECE_B_KNIGHT = 8,
    PIECE_B_BISHOP = 9,
    PIECE_B_ROOK   = 10,
    PIECE_B_QUEEN  = 11,
    PIECE_B_KING   = 12
} piece_t;

/* Castling rights bitmask flags */
typedef enum {
    CASTLE_NONE     = 0,
    CASTLE_WHITE_OO  = 1,
    CASTLE_WHITE_OOO = 2,
    CASTLE_BLACK_OO  = 4,
    CASTLE_BLACK_OOO = 8,
    CASTLE_ALL       = 15
} castle_rights_t;

/* Search score bound classifications for Alpha-Beta / MTD(f) */
typedef enum {
    BOUND_NONE  = 0,
    BOUND_UPPER = 1, /* Fail-Low  (<= alpha) */
    BOUND_LOWER = 2, /* Fail-High (>= beta)  */
    BOUND_EXACT = 3  /* Exact Score (alpha < score < beta) */
} bound_type_t;

/* ============================================================================
 * 3. PACKED 16-BIT MOVE REPRESENTATION
 * ============================================================================
 * Bits 0..5   : Origin square (from_sq, 0..63)
 * Bits 6..11  : Destination square (to_sq, 0..63)
 * Bits 12..15 : Move special flags (promotions, en-passant, castling)
 */

typedef uint16_t move_t;

#define MOVE_NONE ((move_t)0)
#define MOVE_NULL ((move_t)65535)

typedef enum {
    MOVE_FLAG_NORMAL           = 0,
    MOVE_FLAG_EN_PASSANT       = 1,
    MOVE_FLAG_CASTLE           = 2,
    MOVE_FLAG_PROMOTION_KNIGHT = 3,
    MOVE_FLAG_PROMOTION_BISHOP = 4,
    MOVE_FLAG_PROMOTION_ROOK   = 5,
    MOVE_FLAG_PROMOTION_QUEEN  = 6
} move_flag_t;

/* Inline helper constructors and bit-field accessors */
static inline move_t move_make(square_t from, square_t to, move_flag_t flags) {
    return (move_t)(((uint16_t)from & 0x3F) |
                   (((uint16_t)to & 0x3F) << 6) |
                   (((uint16_t)flags & 0x0F) << 12));
}

static inline square_t move_from(move_t m) {
    return (square_t)(m & 0x3F);
}

static inline square_t move_to(move_t m) {
    return (square_t)((m >> 6) & 0x3F);
}

static inline move_flag_t move_flags(move_t m) {
    return (move_flag_t)((m >> 12) & 0x0F);
}

/* ============================================================================
 * 4. DEFERRED HALFKA NNUE DIRTYLOG & ACCUMULATORS
 * ============================================================================
 */

/* INVARIANT: Deferred NNUE Accumulator Updates
 * During move execution (make_move), changed pieces are strictly logged into
 * dirty_log_t without invoking SIMD vector math. Full AVX-512 accumulator
 * updates are deferred until Stage 4 leaf evaluation (d <= 0).
 */
typedef struct {
    int dirty_num;       /* Number of modified piece tuples (1 to 3) */
    int piece[3];        /* Modified piece identifiers */
    int from_sq[3];      /* Origin square (or SQ_NONE for placements) */
    int to_sq[3];        /* Destination square (or SQ_NONE for captures) */
} dirty_log_t;

/* Dual-perspective feature accumulators for HalfKA NNUE */
typedef struct {
    alignas(64) int16_t v[2][256]; /* [0] = White perspective, [1] = Black perspective */
    uint8_t computed;              /* Flag indicating clean (up-to-date) status */
} accumulator_t;

/* ============================================================================
 * 5. PLY-INDEXED STATE HISTORY STACK (StateInfo)
 * ============================================================================
 * Tracks non-invertible state across tree traversal and search unwinding.
 */

typedef struct state_info_s state_info_t;

struct state_info_s {
    uint64_t      zobrist;             /* 64-bit Zobrist position hash key */
    uint8_t       halfmove_clock;      /* 50-move rule counter (0..100) */
    uint16_t      game_ply;            /* Total half-moves played from start */
    uint8_t       castling_rights;     /* 4-bit castling state (16 states) */
    square_t      ep_square;           /* En-passant target square (or SQ_NONE) */
    piece_type_t  captured_piece;      /* Captured piece type (or PIECE_TYPE_NONE) */
    dirty_log_t   dirty_log;           /* Deferred NNUE piece modification log */
    state_info_t* previous;            /* Pointer to parent ply state_info */
};

/* ============================================================================
 * 6. PER-THREAD SEARCH STACK FRAME (SearchStack)
 * ============================================================================
 */

typedef struct {
    int           ply;                 /* Ply distance from root node */
    uint8_t       gen;                 /* Current search generation counter */
    accumulator_t accumulator;         /* Ply-indexed feature accumulator */
    move_t        killers[2];          /* Primary and secondary killer moves */
    move_t        pv_line[MAX_DEPTH];  /* Thread-local triangular PV line */
    int           pv_length;           /* PV line length at current ply */
} search_stack_t;

/* ============================================================================
 * 7. LOCKLESS TRANSPOSITION TABLE ENTRIES (16-Byte Aligned)
 * ============================================================================
 */

/* Mainline Transposition Table Entry (TT_White / TT_Black) */
typedef struct {
    uint64_t key_xor_data; /* zobrist_key ^ payload_64 (Lockless verification) */
    uint64_t payload_64;   /* Packed: move(16), score(16), eval(16), depth(8), bound(2), gen(6) */
} tt_entry_t;

/* Quiescent Transposition Table Entry (QTT_White / QTT_Black) */
typedef struct {
    uint64_t key_xor_data; /* zobrist_key ^ payload_64 (Lockless verification) */
    uint64_t payload_64;   /* Packed payload fields */
} qtt_entry_t;

/* 64-byte L1 cache-line bucket holding 4 associative 16-byte slots */
typedef struct {
    tt_entry_t slots[4];
} alignas(64) tt_bucket_t;

typedef struct {
    qtt_entry_t slots[4];
} alignas(64) qtt_bucket_t;

#endif /* OCTOPSP_TYPES_H */
