/* =========================================================================
 * src/octopssp/templates/mtd_search_stage3_tmpl.h
 * Stage 3: Strategic Quiet Moves, LMR Reductions, Killer Slots & History
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef HISTORY_PRUNING_GUARD
#define HISTORY_PRUNING_GUARD 8192
#endif

/* Track failed-low quiet moves in Stage 3 for symmetric history malus */
uint16_t quiets_tried[64];
int quiet_count = 0;

/* Probe Stage 3 Killer Move Slots before initializing MovePicker Stage 3 */
uint16_t killer0 = ss->killer[curr_ply][0];
uint16_t killer1 = ss->killer[curr_ply][1];

for (int k_idx = 0; k_idx < 2; k_idx++) {
    uint16_t k_move = (k_idx == 0) ? killer0 : killer1;
    if (k_move == MOVE_NONE || k_move == tt_move) continue;
    if (k_idx == 1 && k_move == killer0) continue;
    if (UNPACK_MOVE_FLAGS(k_move) != FLAG_NORMAL) continue;

    square_t k_from = (square_t)UNPACK_MOVE_FROM(k_move);
    square_t k_to   = (square_t)UNPACK_MOVE_TO(k_move);
    bitboard_t k_from_bb = (1ULL << k_from);
    bitboard_t k_to_bb   = (1ULL << k_to);

    if (!(k_from_bb & brd->PLAYER(all_pieces)) || (k_to_bb & brd->all_pieces)) continue;

    bool k_pseudo_legal = false;
    if (k_from_bb & brd->PLAYER(pawns)) {
        if (!(k_from_bb & PLAYER_PROMOTION_RANK)) {
            bitboard_t p1 = PAWN_PUSH(k_from_bb) & ~brd->all_pieces;
            bitboard_t p2 = ((k_from_bb & PLAYER_PAWN_START_RANK) && p1) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
            k_pseudo_legal = ((p1 | p2) & k_to_bb) != 0ULL;
        }
    } else if (k_from_bb & brd->PLAYER(knights)) {
        k_pseudo_legal = (knight_attacks[k_from] & k_to_bb) != 0ULL;
    } else if (k_from_bb & brd->PLAYER(bishops)) {
        k_pseudo_legal = (bishop_attacks(k_from, brd) & k_to_bb) != 0ULL;
    } else if (k_from_bb & brd->PLAYER(rooks)) {
        k_pseudo_legal = (rook_attacks(k_from, brd) & k_to_bb) != 0ULL;
    } else if (k_from_bb & brd->PLAYER(queens)) {
        k_pseudo_legal = (queen_attacks(k_from, brd) & k_to_bb) != 0ULL;
    } else if (k_from_bb & brd->PLAYER(king)) {
        k_pseudo_legal = (king_attacks[k_from] & k_to_bb) != 0ULL;
    }
    if (!k_pseudo_legal) continue;

    if (PLAYER(octopssp_leaves_king_in_check)(brd, k_move)) continue;

    state_info_t next_st;
    octopssp_state_init(&next_st);
    next_st.previous = st;

    PLAYER(octopssp_make_move)(brd, k_move, &next_st, st);
    ss->ply = curr_ply + 1;
    int16_t score = -OPPONENT(octopssp_mtd_search)(brd, &next_st, ss, -(beta - 1), depth - 1);
    ss->ply = curr_ply;
    PLAYER(octopssp_unmake_move)(brd, k_move, &next_st);

    if (atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
        return 0;
    }

    legal_searched++;

    if (score > best_score) {
        best_score = score;
        best_move = k_move;

        /* Update PV Line on Alpha Improvement */
        ss->pv_table[curr_ply][0] = k_move;
        if (ss->pv_length[curr_ply + 1] > 0) {
            memcpy(&ss->pv_table[curr_ply][1], &ss->pv_table[curr_ply + 1][0],
                   ss->pv_length[curr_ply + 1] * sizeof(uint16_t));
        }
        ss->pv_length[curr_ply] = ss->pv_length[curr_ply + 1] + 1;
    }

    if (score >= beta) {
        ss->stats.stage3_cutoffs++;

        /* Promote secondary killer to primary slot if it caused the cutoff */
        if (k_idx == 1) {
            ss->killer[curr_ply][1] = ss->killer[curr_ply][0];
            ss->killer[curr_ply][0] = k_move;
        }

        /* Gravity History Update (Bonus for cutoff killer, Malus for failed-low quiets) */
        int delta = depth * depth;
        int old_hist = ss->history[PLAYER_COLOR_INDEX][k_from][k_to];
        ss->history[PLAYER_COLOR_INDEX][k_from][k_to] =
            (int16_t)(old_hist + delta - (old_hist * delta / 16384));

        for (int q_idx = 0; q_idx < quiet_count; q_idx++) {
            uint16_t q_move = quiets_tried[q_idx];
            uint8_t q_from = UNPACK_MOVE_FROM(q_move);
            uint8_t q_to   = UNPACK_MOVE_TO(q_move);
            int old_q = ss->history[PLAYER_COLOR_INDEX][q_from][q_to];
            ss->history[PLAYER_COLOR_INDEX][q_from][q_to] =
                (int16_t)(old_q - delta - (old_q * delta / 16384));
        }

        PLAYER(octopssp_tt_write)(
            st->zobrist, k_move, score, static_eval, (int8_t)depth, BOUND_LOWER, tt_generation
        );
        return score;
    }

    if (quiet_count < 64) {
        quiets_tried[quiet_count++] = k_move;
    }
}

PLAYER(octopssp_prep_stage3_movegens)(&picker, brd, st, tt_move);

while ((move = PLAYER(octopssp_get_next_move)(&picker, brd, st)) != MOVE_NONE) {
    if (move == tt_move || move == killer0 || move == killer1) continue;

    if (PLAYER(octopssp_leaves_king_in_check)(brd, move)) continue;

    uint8_t from_sq = UNPACK_MOVE_FROM(move);
    uint8_t to_sq   = UNPACK_MOVE_TO(move);
    int hist_val    = ss->history[PLAYER_COLOR_INDEX][from_sq][to_sq];

    /* Stage 3 Forward Pruning (Late Move Pruning & Futility Pruning, History-Guarded) */
    if (brd->checkers == 0ULL &&
        legal_searched > 0 &&
        hist_val < HISTORY_PRUNING_GUARD &&
        best_score > -SCORE_MATE + MAX_SEARCH_DEPTH &&
        beta > -SCORE_MATE + MAX_SEARCH_DEPTH &&
        beta < SCORE_MATE - MAX_SEARCH_DEPTH) {
        if (depth <= LMP_MAX_DEPTH) {
            int lmp_limit = 3 + depth * depth;
            if (legal_searched >= lmp_limit) {
                continue;
            }
        }
        if (depth <= FUTILITY_MAX_DEPTH &&
            (int32_t)static_eval + (int32_t)FUTILITY_BASE + (int32_t)FUTILITY_MARGIN * depth < (int32_t)beta) {
            continue;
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

        /* Update Killer Slot Register (Keep distinct slots) */
        if (move != ss->killer[curr_ply][0]) {
            ss->killer[curr_ply][1] = ss->killer[curr_ply][0];
            ss->killer[curr_ply][0] = move;
        }

        /* Gravity History Update (Bonus for cutoff quiet, Malus for failed-low quiets) */
        int delta = depth * depth;
        int old_hist = ss->history[PLAYER_COLOR_INDEX][from_sq][to_sq];
        ss->history[PLAYER_COLOR_INDEX][from_sq][to_sq] =
            (int16_t)(old_hist + delta - (old_hist * delta / 16384));

        for (int q_idx = 0; q_idx < quiet_count; q_idx++) {
            uint16_t q_move = quiets_tried[q_idx];
            uint8_t q_from = UNPACK_MOVE_FROM(q_move);
            uint8_t q_to   = UNPACK_MOVE_TO(q_move);
            int old_q = ss->history[PLAYER_COLOR_INDEX][q_from][q_to];
            ss->history[PLAYER_COLOR_INDEX][q_from][q_to] =
                (int16_t)(old_q - delta - (old_q * delta / 16384));
        }

        PLAYER(octopssp_tt_write)(
            st->zobrist, move, score, static_eval, (int8_t)depth, BOUND_LOWER, tt_generation
        );
        return score;
    }

    if (quiet_count < 64) {
        quiets_tried[quiet_count++] = move;
    }
}
