/* =========================================================================
 * src/types.h - Layer 1: DATATYPES & STACK
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_TYPES_H
#define OCTOPUS_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* Primitive fixed-width bit-packed type aliases */
typedef uint64_t bitboard_t;
typedef uint64_t bitboard;       /* Alias for compatibility */
typedef uint8_t  square_t;
typedef uint8_t  piece_type_t;
typedef uint8_t  color_t;
typedef uint16_t move_t;
typedef uint8_t  bound_type_t;

/* Square Enumeration (0..63, A1=0, H8=63) */
enum {
    SQ_A1 = 0,  SQ_B1, SQ_C1, SQ_D1, SQ_E1, SQ_F1, SQ_G1, SQ_H1,
    SQ_A2 = 8,  SQ_B2, SQ_C2, SQ_D2, SQ_E2, SQ_F2, SQ_G2, SQ_H2,
    SQ_A3 = 16, SQ_B3, SQ_C3, SQ_D3, SQ_E3, SQ_F3, SQ_G3, SQ_H3,
    SQ_A4 = 24, SQ_B4, SQ_C4, SQ_D4, SQ_E4, SQ_F4, SQ_G4, SQ_H4,
    SQ_A5 = 32, SQ_B5, SQ_C5, SQ_D5, SQ_E5, SQ_F5, SQ_G5, SQ_H5,
    SQ_A6 = 40, SQ_B6, SQ_C6, SQ_D6, SQ_E6, SQ_F6, SQ_G6, SQ_H6,
    SQ_A7 = 48, SQ_B7, SQ_C7, SQ_D7, SQ_E7, SQ_F7, SQ_G7, SQ_H7,
    SQ_A8 = 56, SQ_B8, SQ_C8, SQ_D8, SQ_E8, SQ_F8, SQ_G8, SQ_H8,
    SQ_NONE = 64
};

/* Color Enumeration */
enum {
    COLOR_WHITE = 0,
    COLOR_BLACK = 1,
    COLOR_NONE  = 2
};

/* Piece Type Enumeration */
enum {
    PIECE_TYPE_NONE   = 0,
    PIECE_TYPE_PAWN   = 1,
    PIECE_TYPE_KNIGHT = 2,
    PIECE_TYPE_BISHOP = 3,
    PIECE_TYPE_ROOK   = 4,
    PIECE_TYPE_QUEEN  = 5,
    PIECE_TYPE_KING   = 6
};

/* Bound Type Enumeration for Transposition Tables */
enum {
    BOUND_NONE  = 0,
    BOUND_UPPER = 1, /* Fail-Low  (<= alpha) */
    BOUND_LOWER = 2, /* Fail-High (>= beta)  */
    BOUND_EXACT = 3  /* Exact Score          */
};

/* Deferred NNUE DirtyLog (Logs up to 3 modified piece tuples per move) */
typedef struct {
    int          dirty_num;
    piece_type_t piece[3];
    square_t     from_sq[3];
    square_t     to_sq[3];
} dirty_log_t;

/* StateInfo History Stack Layout (Allocated per ply on search stack) */
typedef struct state_info_s {
    uint16_t            halfmove_clock;  /* 50-move rule counter */
    uint8_t             castling_rights; /* 4-bit castling state (16 states) */
    square_t            en_passant_sq;   /* En-passant file target square */
    piece_type_t        captured_piece;  /* Type of captured piece */
    uint64_t            zobrist;         /* 64-bit Zobrist hash key */
    dirty_log_t         dirty_log;       /* Deferred NNUE feature updates */
    struct state_info_s *previous;       /* Pointer to parent ply state info */
} state_info_t;

/* Core Board State Struct (Postfix/Suffix Color Naming Standard) */
typedef struct {
    /* White Piece Bitboards (Suffix: _white) */
    bitboard_t pawns_white;
    bitboard_t knights_white;
    bitboard_t bishops_white;
    bitboard_t rooks_white;
    bitboard_t queens_white;
    bitboard_t king_white;

    /* Black Piece Bitboards (Suffix: _black) */
    bitboard_t pawns_black;
    bitboard_t knights_black;
    bitboard_t bishops_black;
    bitboard_t rooks_black;
    bitboard_t queens_black;
    bitboard_t king_black;

    /* Combined Occupancy & Rotated Slicing Bitboards */
    bitboard_t all_pieces;
    bitboard_t file_pieces;
    bitboard_t a1h8_pieces;
    bitboard_t a8h1_pieces;

    /* Pin & Generator Metadata */
    bitboard_t pinned_pieces;
    bitboard_t generator_bitfield;
    bitboard_t pin_ray[64];

    /* Position Context Metadata */
    bool          in_check;
    color_t       side_to_move;
    state_info_t* state;
} board_t;

#endif /* OCTOPUS_TYPES_H */

