/* ========================================================================= */
/* src/octopssp/include/moves.h - Layer 4B: Board Mutations & Legality Guards */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#ifndef OCTOPSSP_MOVES_H
#define OCTOPSSP_MOVES_H

#include <stdint.h>
#include <stdbool.h>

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

#if __has_include("bitboards.h")
#include "bitboards.h"
#elif __has_include("octopssp/include/bitboards.h")
#include "octopssp/include/bitboards.h"
#else
#include "../bitboards.h"
#endif

#if __has_include("movegens.h")
#include "movegens.h"
#elif __has_include("octopssp/include/movegens.h")
#include "octopssp/include/movegens.h"
#else
#include "../movegens.h"
#endif

/* Forward Board State Mutations */
void octopssp_make_move_white(board_t* brd, uint16_t move, state_info_t* st, state_info_t* prev_st);
void octopssp_make_move_black(board_t* brd, uint16_t move, state_info_t* st, state_info_t* prev_st);

/* Reverse Board State Restoration */
void octopssp_unmake_move_white(board_t* brd, uint16_t move, const state_info_t* st);
void octopssp_unmake_move_black(board_t* brd, uint16_t move, const state_info_t* st);

/* Fast 1-Cycle Pin Legality Guards */
bool octopssp_leaves_king_in_check_white(const board_t* brd, uint16_t move, const state_info_t* st);
bool octopssp_leaves_king_in_check_black(const board_t* brd, uint16_t move, const state_info_t* st);

#endif /* OCTOPSSP_MOVES_H */
