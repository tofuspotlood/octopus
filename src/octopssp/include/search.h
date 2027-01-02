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
#include <stdatomic.h>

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

/* Static Exchange Evaluation (SEE) & Stage 4 Delta Pruning Values
 * Scaled to native Layer 5 NNUE internal units (~360 per pawn) */
#define SEE_VAL_PAWN         360
#define SEE_VAL_KNIGHT       1150
#define SEE_VAL_BISHOP       1200
#define SEE_VAL_ROOK         1800
#define SEE_VAL_QUEEN        3250
#define SEE_VAL_KING         20000
#define QSEARCH_DELTA_MARGIN 720

/* Mainline Forward Pruning & LMR Parameters (Native NNUE Scale) */
#define RFP_MAX_DEPTH        6
#define RFP_MARGIN           300
#define FUTILITY_MAX_DEPTH   5
#define FUTILITY_BASE        360
#define FUTILITY_MARGIN      300
#define LMP_MAX_DEPTH        5
#define SEE_STAGE2_MAX_DEPTH 4
#define SEE_STAGE2_MARGIN    360
#define LMR_MAX_DEPTH        64
#define LMR_MAX_MOVES        64

static inline int16_t octopssp_see_piece_value(piece_type_t pt) {
    switch (pt) {
        case PIECE_TYPE_PAWN:   return SEE_VAL_PAWN;
        case PIECE_TYPE_KNIGHT: return SEE_VAL_KNIGHT;
        case PIECE_TYPE_BISHOP: return SEE_VAL_BISHOP;
        case PIECE_TYPE_ROOK:   return SEE_VAL_ROOK;
        case PIECE_TYPE_QUEEN:  return SEE_VAL_QUEEN;
        case PIECE_TYPE_KING:   return SEE_VAL_KING;
        default:                return 0;
    }
}

typedef struct {
    uint16_t move;
    int16_t  score;
} pv_slot_t;

typedef struct {
    uint64_t nodes;           /* Normal (d > 0) legal search nodes */
    uint64_t qnodes;          /* Quiescent (d <= 0) legal search nodes */
    uint64_t nnue_evals;      /* HalfKAv2 NNUE leaf evaluations */
    uint64_t tt_hits;         /* Mainline Transposition Table hits */
    uint64_t qtt_hits;        /* Quiescent Transposition Table hits */
    uint64_t stage1_cutoffs;  /* Beta cutoffs caused by TT/Hash move */
    uint64_t stage2_cutoffs;  /* Beta cutoffs caused by Tactical Captures */
    uint64_t stage3_cutoffs;  /* Beta cutoffs caused by Quiet Moves */
    int      seldepth;        /* Maximum selective search depth reached (in plies) */
} search_stats_t;

typedef struct {
    uint16_t pv_table[MAX_SEARCH_DEPTH][MAX_SEARCH_DEPTH];
    uint8_t  pv_length[MAX_SEARCH_DEPTH];
    uint16_t killer[MAX_SEARCH_DEPTH][2];
    int16_t  history[2][64][64];
    int      ply;
    search_stats_t stats;
} search_stack_t;

/* Cooperative Search Abort Flag (Polled in Layer 6, Controlled by Layer 7) */
extern atomic_bool g_octopssp_stop_search;

/* Precomputed Logarithmic LMR Reduction Table [depth][legal_searched] */
extern const uint8_t g_lmr_table[LMR_MAX_DEPTH][LMR_MAX_MOVES];

/* Perspective-Split Search & SEE Driver Function Declarations */
bool octopssp_see_ge_white(const board_t* brd, uint16_t move, int16_t threshold);
bool octopssp_see_ge_black(const board_t* brd, uint16_t move, int16_t threshold);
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
    ss->stats.nodes = 0ULL;
    ss->stats.qnodes = 0ULL;
    ss->stats.nnue_evals = 0ULL;
    ss->stats.tt_hits = 0ULL;
    ss->stats.qtt_hits = 0ULL;
    ss->stats.stage1_cutoffs = 0ULL;
    ss->stats.stage2_cutoffs = 0ULL;
    ss->stats.stage3_cutoffs = 0ULL;
    ss->stats.seldepth = 0;
}

#endif /* OCTOPSSP_SEARCH_H */
