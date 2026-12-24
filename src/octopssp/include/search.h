/* ========================================================================= */
/* src/octopssp/include/search.h - Layer 6 Data Structures & Declarations   */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#ifndef OCTOPSSP_SEARCH_H
#define OCTOPSSP_SEARCH_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "types.h"
#include "bitboards.h"
#include "tt.h"
#include "qtt.h"
#include "eval.h"
#include "moves.h"
#include "movegens.h"

#define MAX_SEARCH_DEPTH 128
#define SCORE_INFINITE   32000
#define SCORE_MATE       30000
#define SCORE_DRAW       0

typedef struct {
    uint16_t move;
    int16_t  score;
} pv_slot_t;

typedef struct {
    uint16_t pv_table[MAX_SEARCH_DEPTH][MAX_SEARCH_DEPTH];
    uint8_t  pv_length[MAX_SEARCH_DEPTH];
    uint16_t killer[MAX_SEARCH_DEPTH][2];
    int16_t  history[2][64][64];
    int      ply;
} search_stack_t;

/* Perspective-Split Search Driver Function Declarations */
int16_t octopssp_mtd_search_white(board_t* brd, state_info_t* st, search_stack_t* ss, int16_t beta, int depth);
int16_t octopssp_mtd_search_black(board_t* brd, state_info_t* st, search_stack_t* ss, int16_t beta, int depth);

/* Node Entry Draw Detection Helper */
bool octopssp_is_draw(const board_t* brd, const state_info_t* st, int ply);

/* Search Stack Frame Initialization Helper */
static inline void octopssp_search_stack_init(search_stack_t* ss) {
    if (!ss) return;
    for (int d = 0; d < MAX_SEARCH_DEPTH; d++) {
        ss->pv_length[d] = 0;
        ss->killer[d][0] = MOVE_NONE;
        ss->killer[d][1] = MOVE_NONE;
        for (int p = 0; p < MAX_SEARCH_DEPTH; p++) {
            ss->pv_table[d][p] = MOVE_NONE;
        }
    }
    for (int c = 0; c < 2; c++) {
        for (int f = 0; f < 64; f++) {
            for (int t = 0; t < 64; t++) {
                ss->history[c][f][t] = 0;
            }
        }
    }
    ss->ply = 0;
}

#endif /* OCTOPSSP_SEARCH_H */
