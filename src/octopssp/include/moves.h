/* ========================================================================= */
/* src/octopssp/include/moves.h - Layer 4B: Board Mutations & Legality Guards */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#ifndef OCTOPSSP_MOVES_H
#define OCTOPSSP_MOVES_H

#include <stdint.h>
#include <stdbool.h>

#include "types.h"
#include "state_info.h"
#include "bitboards.h"
#include "movegens.h"
#include "zobrist.h"

/* Forward Board State Mutations */
void octopssp_make_move_white(board_t* brd, uint16_t move, state_info_t* st, state_info_t* prev_st);
void octopssp_make_move_black(board_t* brd, uint16_t move, state_info_t* st, state_info_t* prev_st);

/* Reverse Board State Restoration */
void octopssp_unmake_move_white(board_t* brd, uint16_t move, const state_info_t* st);
void octopssp_unmake_move_black(board_t* brd, uint16_t move, const state_info_t* st);

/* Fast 1-Cycle Pin Legality Guards */
bool octopssp_leaves_king_in_check_white(const board_t* brd, uint16_t move);
bool octopssp_leaves_king_in_check_black(const board_t* brd, uint16_t move);

#endif /* OCTOPSSP_MOVES_H */
