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
#include <stdlib.h>

bool octopssp_eval_init(void) {
    return octopssp_nnue_init();
}

bool octopssp_eval_verify_accuracy(void) {
    board_t brd;
    state_info_t st;

    /* 1. Startpos evaluation balance */
    if (!octopus_set_board_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", &brd, &st)) {
        return false;
    }
    int16_t eval_w = octopssp_eval_position(&brd, &st);
    if (abs(eval_w) > 120) {
        return false;
    }

    board_t brd_b;
    state_info_t st_b;
    if (!octopus_set_board_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1", &brd_b, &st_b)) {
        return false;
    }
    int16_t eval_b = octopssp_eval_position_side(&brd_b, &st_b, COLOR_BLACK);
    if (eval_w != eval_b) {
        return false;
    }

    /* 2. Material sensitivity: White Queen loss */
    if (!octopus_set_board_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPP1PPP/RNB1KBNR w KQkq - 0 1", &brd, &st)) {
        return false;
    }
    int16_t eval_no_wq = octopssp_eval_position(&brd, &st);
    if ((eval_w - eval_no_wq) < 400) {
        return false;
    }

    /* 3. Material sensitivity: Black Queen loss */
    if (!octopus_set_board_fen("rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", &brd, &st)) {
        return false;
    }
    int16_t eval_no_bq = octopssp_eval_position(&brd, &st);
    if ((eval_no_bq - eval_w) < 400) {
        return false;
    }

    /* 4. Endgame: K+Q vs K */
    if (!octopus_set_board_fen("8/8/8/8/8/4k3/8/4KQ2 w - - 0 1", &brd, &st)) {
        return false;
    }
    int16_t eval_kq = octopssp_eval_position(&brd, &st);
    if (eval_kq < 300) {
        return false;
    }

    /* 5. Endgame: K vs K+Q */
    if (!octopus_set_board_fen("4kq2/8/4K3/8/8/8/8/8 w - - 0 1", &brd, &st)) {
        return false;
    }
    int16_t eval_k_vq = octopssp_eval_position(&brd, &st);
    if (eval_k_vq > -300) {
        return false;
    }

    /* 6. Endgame: Bare Kings */
    if (!octopus_set_board_fen("8/8/8/4k3/8/8/4K3/8 w - - 0 1", &brd, &st)) {
        return false;
    }
    int16_t eval_bare = octopssp_eval_position(&brd, &st);
    if (abs(eval_bare) > 100) {
        return false;
    }

    return true;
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
