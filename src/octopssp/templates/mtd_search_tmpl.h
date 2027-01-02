/* =========================================================================
 * src/octopssp/templates/mtd_search_tmpl.h
 * Master Perspective-Split MTD(f) Zero-Window Search Driver Template
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

int16_t PLAYER(octopssp_mtd_search)(board_t* brd, state_info_t* st, search_stack_t* ss, int16_t beta, int depth) {
    /* Check cooperative search abort flag every 2048 total nodes */
    if (((ss->stats.nodes + ss->stats.qnodes) & 2047ULL) == 0ULL &&
        atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
        return 0;
    }

    /* Update selective depth high-water mark (covers both mainline and quiescence search) */
    if (ss->ply > ss->stats.seldepth) {
        ss->stats.seldepth = ss->ply;
    }

    /* 0. Max Search Depth / Ply Safety Guard (Prevents array out-of-bounds on search stack) */
    if (ss->ply >= MAX_SEARCH_DEPTH - 1) {
        ss->stats.nnue_evals++;
        return PLAYER(octopssp_eval_position)(brd, st);
    }

    if (depth <= 0) {
        #include "mtd_search_stage4_tmpl.h"
    } else {
        #include "mtd_search_stage1_tmpl.h"
        #include "mtd_search_stage2_tmpl.h"
        #include "mtd_search_stage3_tmpl.h"

        /* Generator Exhaustion Handling (Checkmate vs. Stalemate) */
        if (legal_searched == 0) {
            if (st->checkers != 0ULL) {
                return -SCORE_MATE + ss->ply;
            }
            return SCORE_DRAW;
        }

        if (atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
            return 0;
        }

        /* Store Fail-Low Upper Bound in Transposition Table */
        PLAYER(octopssp_tt_write)(
            st->zobrist, best_move, best_score, static_eval, (int8_t)depth, BOUND_UPPER, tt_generation
        );
        return best_score;
    }
}
