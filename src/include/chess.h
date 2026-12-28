/* =========================================================================
 * src/include/chess.h - Layer 2: General Chess Helper Kernel
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSSP_CHESS_H
#define OCTOPSSP_CHESS_H

#include <stdbool.h>
#include <stdint.h>

#if __has_include("types.h")
#include "types.h"
#elif __has_include("octopssp/include/types.h")
#include "octopssp/include/types.h"
#else
#include "../types.h"
#endif

#if __has_include("state_info.h")
#include "state_info.h"
#elif __has_include("octopssp/include/state_info.h")
#include "octopssp/include/state_info.h"
#else
#include "../state_info.h"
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

/* Parses a pure piece-placement FEN string into board_t.
 * Resets the board, populates piece bitboards and occupancies, and verifies king presence.
 * Returns true if both white and black kings are present, false otherwise. */
bool octopus_chess_parse_fen(const char* fen_str, board_t* brd);

/* Extracts piece type (1..6 for friendly, 7..12 for enemy relative to perspective) and oriented square (flipped for black perspective) */
uint8_t octopus_get_oriented_piece_and_sq(const board_t* brd, square_t sq, color_t perspective, square_t* out_sq);

#endif /* OCTOPSSP_CHESS_H */
