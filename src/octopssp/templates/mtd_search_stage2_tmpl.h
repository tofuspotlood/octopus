/* =========================================================================
 * src/octopssp/templates/mtd_search_stage2_tmpl.h
 * Stage 2: Tactical Loud Captures & Equal Promotions
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

PLAYER(octopssp_prep_stage2_movegens)(&picker, brd, st, tt_move);

while ((move = PLAYER(octopssp_get_next_move)(&picker, brd, st)) != MOVE_NONE) {
    if (move == tt_move) continue;

    if (PLAYER(octopssp_leaves_king_in_check)(brd, move)) continue;

    /* Stage 2 Capture SEE Pruning at shallow depths (skip promotions, castles & first legal move) */
    uint8_t m_flags = UNPACK_MOVE_FLAGS(move);
    if (legal_searched > 0 &&
        depth <= 4 &&
        brd->checkers == 0ULL &&
        (m_flags == FLAG_NORMAL || m_flags == FLAG_EN_PASSANT)) {
        if (!PLAYER(octopssp_see_ge)(brd, move, (int16_t)(-150 * depth))) {
            continue;
        }
    }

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

    legal_searched++;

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
        ss->stats.stage2_cutoffs++;
        PLAYER(octopssp_tt_write)(
            st->zobrist, move, score, static_eval, (int8_t)depth, BOUND_LOWER, tt_generation
        );
        return score;
    }
}
