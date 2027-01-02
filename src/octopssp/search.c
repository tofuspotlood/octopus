/* ========================================================================= */
/* src/octopssp/search.c - OctoPSSP Core Search Kernel Translation Unit      */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                   */
/* ========================================================================= */

#include "search.h"
#include "eval.h"
#include "moves.h"
#include "movegens.h"
#include "tt.h"
#include "qtt.h"
#include "types.h"
#include "macro_utils.h"
#include <string.h>

/* Cooperative Search Abort Flag */
atomic_bool g_octopssp_stop_search = false;

/* Repetition & 50-Move Draw Detection Kernel */
bool octopssp_is_draw(const board_t* brd, const state_info_t* st, int ply) {
    (void)brd;
    if (!st || ply <= 0) return false;

    /* 1. 50-Move Rule Check */
    if (st->halfmove_clock >= 100) {
        return true;
    }

    /* 2. Search Stack Repetition Check */
    uint64_t target_key = st->zobrist;
    const state_info_t* curr = st->previous;

    for (int i = 2; i <= st->halfmove_clock && curr != NULL && curr->previous != NULL; i += 2) {
        curr = curr->previous;
        if (curr != NULL && curr->zobrist == target_key) {
            return true;
        }
        curr = curr->previous;
    }

    return false;
}

/* Perspective Split Pass 1: White Search & SEE Driver */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black
#define PLAYER_COLOR_INDEX 0
#include "see_tmpl.h"
#include "mtd_search_tmpl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR
#undef PLAYER_COLOR_INDEX

/* Perspective Split Pass 2: Black Search & SEE Driver */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white
#define PLAYER_COLOR_INDEX 1
#include "see_tmpl.h"
#include "mtd_search_tmpl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR
#undef PLAYER_COLOR_INDEX
