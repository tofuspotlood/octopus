/* =========================================================================
 * src/octopssp/templates/mtd_search_stage4_tmpl.h
 * Stage 4: Quiescence Search (qsearch), Stand-Pat Evaluation & Leaf Resolution
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

int curr_ply = ss->ply;

/* Increment Quiescent (d <= 0) Legal Node Counter */
ss->stats.qnodes++;

/* 1. Terminal Leaf Node PV Initialization */
ss->pv_length[curr_ply] = 0;

/* 2. Stand-Pat HalfKAv2 NNUE Leaf Evaluation */
int16_t stand_pat = PLAYER(octopssp_eval_position)(brd, st);
ss->stats.nnue_evals++;

if (stand_pat >= beta) {
    return stand_pat;
}

int16_t best_score = stand_pat;
uint16_t best_move = MOVE_NONE;
move_picker_t picker;
uint16_t move = MOVE_NONE;

/* 3. Dispatch Stage 2 Tactical Captures for Quiescence Search (Castles Disabled) */
PLAYER(octopssp_prep_stage2_movegens)(&picker, brd, st, MOVE_NONE);
picker.generator_bitfield &= ~STAGE2_CASTLE_ALL_MASK;

while ((move = PLAYER(octopssp_get_next_move)(&picker, brd, st)) != MOVE_NONE) {
    if (PLAYER(octopssp_leaves_king_in_check)(brd, move)) continue;

    /* Delta Pruning: Skip captures that cannot raise stand_pat to beta (skip on promotions/check/mate) */
    uint8_t flags = UNPACK_MOVE_FLAGS(move);
    if (brd->checkers == 0ULL &&
        beta < SCORE_MATE - MAX_SEARCH_DEPTH &&
        (flags < FLAG_PROMOTION_KNIGHT || flags > FLAG_PROMOTION_QUEEN)) {
        piece_type_t victim_pt = PIECE_TYPE_NONE;
        if (flags == FLAG_EN_PASSANT) {
            victim_pt = PIECE_TYPE_PAWN;
        } else {
            bitboard_t to_bb = (1ULL << UNPACK_MOVE_TO(move));
            if (to_bb & brd->OPPONENT(pawns))        victim_pt = PIECE_TYPE_PAWN;
            else if (to_bb & brd->OPPONENT(knights)) victim_pt = PIECE_TYPE_KNIGHT;
            else if (to_bb & brd->OPPONENT(bishops)) victim_pt = PIECE_TYPE_BISHOP;
            else if (to_bb & brd->OPPONENT(rooks))   victim_pt = PIECE_TYPE_ROOK;
            else if (to_bb & brd->OPPONENT(queens))  victim_pt = PIECE_TYPE_QUEEN;
        }
        int32_t delta_val = (int32_t)stand_pat + (int32_t)octopssp_see_piece_value(victim_pt) + (int32_t)QSEARCH_DELTA_MARGIN;
        if (delta_val < (int32_t)beta) continue;
    }

    if (!PLAYER(octopssp_see_ge)(brd, move, 0)) continue;

    state_info_t next_st;
    octopssp_state_init(&next_st);
    next_st.previous = st;

    PLAYER(octopssp_make_move)(brd, move, &next_st, st);
    ss->ply = curr_ply + 1;
    int16_t score = -OPPONENT(octopssp_mtd_search)(brd, &next_st, ss, -(beta - 1), depth - 1);
    ss->ply = curr_ply;
    PLAYER(octopssp_unmake_move)(brd, move, &next_st);

    if (atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
        return 0;
    }

    if (score > best_score) {
        best_score = score;
        best_move = move;

        /* Update PV Line on Alpha Improvement */
        ss->pv_table[curr_ply][0] = move;
        if (ss->pv_length[curr_ply + 1] > 0) {
            memcpy(&ss->pv_table[curr_ply][1], &ss->pv_table[curr_ply + 1][0],
                   ss->pv_length[curr_ply + 1] * sizeof(uint16_t));
        }
        ss->pv_length[curr_ply] = ss->pv_length[curr_ply + 1] + 1;
    }

    if (score >= beta) {
        PLAYER(octopssp_qtt_write)(
            st->zobrist, move, score, stand_pat, (int8_t)depth, BOUND_LOWER, tt_generation
        );
        return score;
    }
}

PLAYER(octopssp_qtt_write)(
    st->zobrist, best_move, best_score, stand_pat, (int8_t)depth, BOUND_UPPER, tt_generation
);

return best_score;
