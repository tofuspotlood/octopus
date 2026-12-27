/* =========================================================================
 * src/octopssp/include/eval.h - Layer 5b: HALFKAv2_HM EVALUATION WRAPPER
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSP_EVAL_H
#define OCTOPSP_EVAL_H

#include <stdbool.h>
#include <stdint.h>

#include "types.h"
#include "state_info.h"
#include "chess.h"
#include "nnue.h"

/* Initializes Layer 5 NNUE evaluation pipeline parameters.
 * Returns true on success (or when using default baseline), false if specified file load fails. */
bool octopssp_eval_init(const char* weights_file);

/* Perspective-split compile-time leaf node NNUE evaluation routines */
int16_t octopssp_eval_position_white(const board_t* brd, state_info_t* st);
int16_t octopssp_eval_position_black(const board_t* brd, state_info_t* st);

/* Side-to-move dynamic evaluation dispatcher wrapper */
int16_t octopssp_eval_position_side(const board_t* brd, state_info_t* st, color_t side_to_move);

/* Default evaluation routine (White perspective / backward compatibility) */
int16_t octopssp_eval_position(const board_t* brd, state_info_t* st);

#endif /* OCTOPSP_EVAL_H */
