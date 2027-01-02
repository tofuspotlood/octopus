/* =========================================================================
 * src/octopssp/templates/mtd_search_stage3_tmpl.h
 * Stage 3: Strategic Quiet Moves, LMR Reductions, Killer Slots & History
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

PLAYER(octopssp_prep_stage3_movegens)(&picker, brd, st, tt_move);

while ((move = PLAYER(octopssp_get_next_move)(&picker, brd, st)) != MOVE_NONE) {
    if (move == tt_move) continue;

    if (PLAYER(octopssp_leaves_king_in_check)(brd, move)) continue;

    /* Stage 3 Forward Pruning (Late Move Pruning & Futility Pruning) */
    if (brd->checkers == 0ULL &&
        legal_searched > 0 &&
        best_score > -SCORE_MATE + MAX_SEARCH_DEPTH &&
        beta > -SCORE_MATE + MAX_SEARCH_DEPTH &&
        beta < SCORE_MATE - MAX_SEARCH_DEPTH) {
        if (depth <= LMP_MAX_DEPTH) {
            int lmp_limit = 3 + depth * depth;
            if (legal_searched >= lmp_limit) {
                break;
            }
        }
        if (depth <= FUTILITY_MAX_DEPTH &&
            (int32_t)static_eval + (int32_t)FUTILITY_BASE + (int32_t)FUTILITY_MARGIN * depth < (int32_t)beta) {
            break;
        }
    }

    state_info_t next_st;
    octopssp_state_init(&next_st);
    next_st.previous = st;

    /* Table-Driven Late Move Reduction (LMR) Calculation */
    int reduction = 0;
    if (legal_searched >= 3 && depth >= 3 && brd->checkers == 0ULL) {
        int lmr_d = (depth < LMR_MAX_DEPTH) ? depth : (LMR_MAX_DEPTH - 1);
        int lmr_m = (legal_searched < LMR_MAX_MOVES) ? legal_searched : (LMR_MAX_MOVES - 1);
        uint8_t from_sq = UNPACK_MOVE_FROM(move);
        uint8_t to_sq = UNPACK_MOVE_TO(move);
        int hist_val = ss->history[PLAYER_COLOR_INDEX][from_sq][to_sq];
        reduction = (int)g_lmr_table[lmr_d][lmr_m] - (hist_val / 8192);
        if (reduction < 0) reduction = 0;
        if (reduction >= depth - 1) reduction = depth - 2;
    }

    PLAYER(octopssp_make_move)(brd, move, &next_st, st);
    ss->ply = curr_ply + 1;
    int16_t score = -OPPONENT(octopssp_mtd_search)(brd, &next_st, ss, -(beta - 1), depth - 1 - reduction);
    ss->ply = curr_ply;

    /* LMR Re-Search Safety Net */
    if (reduction > 0 && score >= beta &&
        !atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
        ss->ply = curr_ply + 1;
        score = -OPPONENT(octopssp_mtd_search)(brd, &next_st, ss, -(beta - 1), depth - 1);
        ss->ply = curr_ply;
    }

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
        ss->stats.stage3_cutoffs++;

        /* Update Killer Slot Register */
        ss->killer[curr_ply][1] = ss->killer[curr_ply][0];
        ss->killer[curr_ply][0] = move;

        /* Gravity History Update */
        uint8_t from_sq = UNPACK_MOVE_FROM(move);
        uint8_t to_sq = UNPACK_MOVE_TO(move);
        int delta = depth * depth;
        int old_hist = ss->history[PLAYER_COLOR_INDEX][from_sq][to_sq];
        ss->history[PLAYER_COLOR_INDEX][from_sq][to_sq] += delta - (old_hist * delta / 16384);

        PLAYER(octopssp_tt_write)(
            st->zobrist, move, score, static_eval, (int8_t)depth, BOUND_LOWER, tt_generation
        );
        return score;
    }
}
