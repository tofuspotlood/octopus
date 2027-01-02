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

    /* Stage 2 Shallow SEE Pruning: Prune losing captures at shallow depths */
    uint8_t flags = UNPACK_MOVE_FLAGS(move);
    if (depth <= SEE_STAGE2_MAX_DEPTH &&
        brd->checkers == 0ULL &&
        legal_searched > 0 &&
        (flags == FLAG_NORMAL || flags == FLAG_EN_PASSANT)) {
        int16_t see_thresh = (int16_t)(-(int32_t)SEE_STAGE2_MARGIN * depth);
        if (!PLAYER(octopssp_see_ge)(brd, move, see_thresh)) {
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
