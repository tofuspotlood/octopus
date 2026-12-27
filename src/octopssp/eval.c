/* =========================================================================
 * src/octopssp/eval.c - Layer 5b: HALFKAv2_HM EVALUATION WRAPPER
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "eval.h"
#include "nnue.h"
#include "bitboards.h"
#include "chess.h"
#include "macro_utils.h"

bool octopssp_eval_init(const char* weights_file) {
    return octopssp_nnue_init(weights_file);
}

/* ------------------------------------------------------------------------- */
/* Compile-Time Perspective-Split Template Instantiations                   */
/* ------------------------------------------------------------------------- */

/* Instantiation 1: White Player Perspective (octopssp_eval_position_white) */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black
#define PLAYER_COLOR_VAL COLOR_WHITE
#define OPPONENT_COLOR_VAL COLOR_BLACK
#include "eval_tmpl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR
#undef PLAYER_COLOR_VAL
#undef OPPONENT_COLOR_VAL

/* Instantiation 2: Black Player Perspective (octopssp_eval_position_black) */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white
#define PLAYER_COLOR_VAL COLOR_BLACK
#define OPPONENT_COLOR_VAL COLOR_WHITE
#include "eval_tmpl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR
#undef PLAYER_COLOR_VAL
#undef OPPONENT_COLOR_VAL

int16_t octopssp_eval_position_side(const board_t* brd, state_info_t* st, color_t side_to_move) {
    if (side_to_move == COLOR_BLACK) {
        return octopssp_eval_position_black(brd, st);
    }
    return octopssp_eval_position_white(brd, st);
}

int16_t octopssp_eval_position(const board_t* brd, state_info_t* st) {
    return octopssp_eval_position_white(brd, st);
}
