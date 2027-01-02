/* =========================================================================
 * src/include/chess.h - Layer 2: General Chess Helper Kernel
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSSP_CHESS_H
#define OCTOPSSP_CHESS_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "types.h"
#include "state_info.h"

/* Castling Rights Bitfield Masks */
#ifndef CASTLE_WK_MASK
#define CASTLE_WK_MASK 1U
#define CASTLE_WQ_MASK 2U
#define CASTLE_BK_MASK 4U
#define CASTLE_BQ_MASK 8U
#endif

/* Resets board_t struct to a completely empty state */
void octopus_board_clear(board_t* brd);

/* Places or removes a piece on a square, updating piece bitboards,
 * occupancies, rotated line slices, attacks, and pins in lockstep */
void octopus_board_set_piece(board_t* brd, square_t sq, piece_type_t piece, color_t color);

/* Recalculates per-piece-type and aggregated attack bitboards for a side */
void octopus_board_update_attacks(board_t* brd, color_t side);

/* Recalculates pinned pieces and king-to-pinner ray masks for a side */
void octopus_board_update_pins(board_t* brd, color_t side);

/* Performs exhaustive structural consistency validation across all bitboards,
 * occupancies, attacks, pins, and king counts.
 * Returns true if board_t is 100% internally consistent, false otherwise. */
bool octopus_board_check(const board_t* brd);

/* Parses a complete FEN string into board_t and state_info_t, initializing piece occupancies,
 * active side to move, castling rights, en-passant square, halfmove clock, game ply, and Zobrist key.
 * Returns true if the board position is structurally valid and both kings are present. */
bool octopus_set_board_fen(const char* fen_str, board_t* brd, state_info_t* st);

/* Exports internal board_t and state_info_t state back into a standard FEN string buffer. */
void octopus_get_board_fen(const board_t* brd, const state_info_t* st, char* out_buf, size_t buf_len);

/* Extracts piece type and oriented square relative to perspective */
uint8_t octopus_get_oriented_piece_and_sq(const board_t* brd, square_t sq, color_t perspective, square_t* out_sq);

/* Converts a packed 16-bit move_t into standard UCI coordinate notation string (e.g., "e2e4", "a7a8q", "0000").
 * out_str must point to a buffer of at least 6 bytes. */
void octopus_move_to_uci_str(uint16_t move, char* out_str);

#endif /* OCTOPSSP_CHESS_H */
