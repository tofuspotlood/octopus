/* ========================================================================= */
/* src/octopssp/macro_utils.h - Perspective-Split Macro DSL Utilities       */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#ifndef OCTOPUS_MACRO_UTILS_H
#define OCTOPUS_MACRO_UTILS_H

/* Token Concatenation Primitives (Two-stage evaluation for macro expansion) */
#define CONCAT_IMPL(a, b) a ## _ ## b
#define CONCAT(a, b) CONCAT_IMPL(a, b)

/* 
 * Perspective Concatenation Macros
 * Evaluated dynamically at point of invocation inside template headers.
 * Requires PLAYER_COLOR and OPPONENT_COLOR to be defined in the active scope.
 */
#define PLAYER(name)   CONCAT(name, PLAYER_COLOR)
#define OPPONENT(name) CONCAT(name, OPPONENT_COLOR)

/* Runtime color_t Enum Value Mapping Macros */
#define COLOR_VAL_white COLOR_WHITE
#define COLOR_VAL_black COLOR_BLACK

#define PLAYER_COLOR_VAL   CONCAT(COLOR_VAL, PLAYER_COLOR)
#define OPPONENT_COLOR_VAL CONCAT(COLOR_VAL, OPPONENT_COLOR)

/* Directional pawn bitshift primitives */
#define SHIFT_PAWN_PUSH_white(bb) ((bb) << 8)
#define SHIFT_PAWN_PUSH_black(bb) ((bb) >> 8)
#define PAWN_PUSH(bb) CONCAT(SHIFT_PAWN_PUSH, PLAYER_COLOR)(bb)

/* Directional pawn promotion & start rank masks */
#define PROMOTION_RANK_white 0x00FF000000000000ULL /* Rank 7 origin pawns */
#define PROMOTION_RANK_black 0x000000000000FF00ULL /* Rank 2 origin pawns */
#define PLAYER_PROMOTION_RANK CONCAT(PROMOTION_RANK, PLAYER_COLOR)

#define PAWN_START_RANK_white 0x000000000000FF00ULL /* Rank 2 origin pawns */
#define PAWN_START_RANK_black 0x00FF000000000000ULL /* Rank 7 origin pawns */
#define PLAYER_PAWN_START_RANK CONCAT(PAWN_START_RANK, PLAYER_COLOR)

/* Castling helper constants */
#define KING_SQ_white SQ_E1
#define KING_SQ_black SQ_E8
#define PLAYER_KING_SQ CONCAT(KING_SQ, PLAYER_COLOR)

#define SHORT_CASTLE_SQ_white SQ_G1
#define SHORT_CASTLE_SQ_black SQ_G8
#define PLAYER_SHORT_CASTLE_SQ CONCAT(SHORT_CASTLE_SQ, PLAYER_COLOR)

#define LONG_CASTLE_SQ_white SQ_C1
#define LONG_CASTLE_SQ_black SQ_C8
#define PLAYER_LONG_CASTLE_SQ CONCAT(LONG_CASTLE_SQ, PLAYER_COLOR)

#define SHORT_CASTLE_PATH_white ((1ULL << SQ_F1) | (1ULL << SQ_G1))
#define SHORT_CASTLE_PATH_black ((1ULL << SQ_F8) | (1ULL << SQ_G8))
#define PLAYER_SHORT_CASTLE_PATH CONCAT(SHORT_CASTLE_PATH, PLAYER_COLOR)

#define LONG_CASTLE_PATH_white ((1ULL << SQ_D1) | (1ULL << SQ_C1) | (1ULL << SQ_B1))
#define LONG_CASTLE_PATH_black ((1ULL << SQ_D8) | (1ULL << SQ_C8) | (1ULL << SQ_B8))
#define PLAYER_LONG_CASTLE_PATH CONCAT(LONG_CASTLE_PATH, PLAYER_COLOR)

#define CASTLE_SHORT_RIGHT_white (1 << 0)
#define CASTLE_SHORT_RIGHT_black (1 << 2)
#define PLAYER_CASTLE_SHORT_RIGHT CONCAT(CASTLE_SHORT_RIGHT, PLAYER_COLOR)

#define CASTLE_LONG_RIGHT_white (1 << 1)
#define CASTLE_LONG_RIGHT_black (1 << 3)
#define PLAYER_CASTLE_LONG_RIGHT CONCAT(CASTLE_LONG_RIGHT, PLAYER_COLOR)

/* En Passant Capture Square Helper */
#define EP_CAP_SQ_white(to_sq) ((square_t)((to_sq) - 8))
#define EP_CAP_SQ_black(to_sq) ((square_t)((to_sq) + 8))

/* Castling Rook Origin & Destination Squares */
#define ROOK_FROM_SHORT_white SQ_H1
#define ROOK_TO_SHORT_white   SQ_F1
#define ROOK_FROM_SHORT_black SQ_H8
#define ROOK_TO_SHORT_black   SQ_F8

#define ROOK_FROM_LONG_white  SQ_A1
#define ROOK_TO_LONG_white    SQ_D1
#define ROOK_FROM_LONG_black  SQ_A8
#define ROOK_TO_LONG_black    SQ_D8

/* Perspective Pawn Attacks Shift Macros */
#define SHIFT_PAWN_ATTACKS_white(pawns) \
    (((pawns & ~0x0101010101010101ULL) << 7) | ((pawns & ~0x8080808080808080ULL) << 9))

#define SHIFT_PAWN_ATTACKS_black(pawns) \
    (((pawns & ~0x8080808080808080ULL) >> 7) | ((pawns & ~0x0101010101010101ULL) >> 9))

#define PLAYER_PAWN_ATTACKS(pawns) \
    CONCAT(SHIFT_PAWN_ATTACKS, PLAYER_COLOR)(pawns)

#endif /* OCTOPUS_MACRO_UTILS_H */
