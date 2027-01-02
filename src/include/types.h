/* ========================================================================= */
/* src/types.h - Layer 1: DATATYPES & BOARD STATE FRAME                    */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#ifndef OCTOPSSP_TYPES_H
#define OCTOPSSP_TYPES_H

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

/* Standard 16-Bit Packed Move Bitfield Utilities */
#ifndef PACK_MOVE
#define PACK_MOVE(from, to, flags)     ((uint16_t)(((uint16_t)(to) & 0x3F) | (((uint16_t)(from) & 0x3F) << 6) | (((uint16_t)(flags) & 0x0F) << 12)))
#define UNPACK_MOVE_TO(m)    ((uint8_t)((m) & 0x3F))
#define UNPACK_MOVE_FROM(m)  ((uint8_t)(((m) >> 6) & 0x3F))
#define UNPACK_MOVE_FLAGS(m) ((uint8_t)(((m) >> 12) & 0x0F))
#define MOVE_NONE            0x0000U

enum {
    FLAG_NORMAL           = 0,
    FLAG_PROMOTION_KNIGHT = 1,
    FLAG_PROMOTION_BISHOP = 2,
    FLAG_PROMOTION_ROOK   = 3,
    FLAG_PROMOTION_QUEEN  = 4,
    FLAG_EN_PASSANT       = 5,
    FLAG_CASTLE_SHORT     = 6,
    FLAG_CASTLE_LONG      = 7
};
#endif

/* Forward Declaration of Stack Frame Structure */
struct state_info;
typedef struct state_info state_info_t;

/* Board State Frame */
#ifndef OCTOPSSP_BOARD_T_DEFINED
#define OCTOPSSP_BOARD_T_DEFINED
typedef struct board_s {
    /* 1. Piece Bitboards (White) */
    bitboard pawns_white;
    bitboard knights_white;
    bitboard bishops_white;
    bitboard rooks_white;
    bitboard queens_white;
    bitboard king_white;

    /* 2. Piece Bitboards (Black) */
    bitboard pawns_black;
    bitboard knights_black;
    bitboard bishops_black;
    bitboard rooks_black;
    bitboard queens_black;
    bitboard king_black;

    /* 3. Color & Total Occupancies */
    bitboard all_pieces_white;
    bitboard all_pieces_black;
    bitboard all_pieces;

    /* 4. Rotated Occupancies for Line Slicing */
    bitboard file_pieces;
    bitboard a1h8_pieces;
    bitboard a8h1_pieces;

    /* 5. Per-Piece-Type Attack Bitboards (White) */
    bitboard pawns_attacks_white;
    bitboard knights_attacks_white;
    bitboard bishops_attacks_white;
    bitboard rooks_attacks_white;
    bitboard queens_attacks_white;
    bitboard king_attacks_white;

    /* 6. Per-Piece-Type Attack Bitboards (Black) */
    bitboard pawns_attacks_black;
    bitboard knights_attacks_black;
    bitboard bishops_attacks_black;
    bitboard rooks_attacks_black;
    bitboard queens_attacks_black;
    bitboard king_attacks_black;

    /* 7. Aggregated Threat Bitboards */
    bitboard all_attacks_white;
    bitboard all_attacks_black;

    /* 8. Dynamic Pin, Checker & Hash Metadata */
    bitboard pinned_pieces;
    bitboard pin_ray[64];
    bitboard checkers;
    bitboard zobrist;

    /* 9. MovePicker Generator State Mask */
    uint64_t generator_bitfield;
} board_t;
#endif

#endif /* OCTOPSSP_TYPES_H */
