/* =========================================================================
 * src/octopssp/templates/mtd_search_stage1_tmpl.h
 * Stage 1: Draw Verification, TT & Inter-Table QTT Probing, NMP & Hash Candidate Search
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

int curr_ply = ss->ply;

/* Increment Normal (d > 0) Legal Node Counter */
ss->stats.nodes++;

/* 1. Reset Local PV Line Length for Current Ply */
ss->pv_length[curr_ply] = 0;

/* 2. Pre-Move Draw Check (50-Move Rule & Search Stack Repetition) */
if (curr_ply > 0 && octopssp_is_draw(brd, st, curr_ply)) {
    return SCORE_DRAW;
}

/* 3. Layer 3 Mainline Transposition Table Probe */
uint16_t tt_move = MOVE_NONE;
int16_t tt_score = 0;
int16_t tt_static_eval = 0;
int8_t tt_depth = 0;
uint8_t tt_bound = BOUND_NONE;

bool tt_hit = PLAYER(octopssp_tt_probe)(
    st->zobrist, &tt_move, &tt_score, &tt_static_eval, &tt_depth, &tt_bound, tt_generation
);

if (tt_hit) {
    ss->stats.tt_hits++;
}

/* Mainline TT Cutoff Verification */
if (tt_hit && tt_depth >= (int8_t)depth) {
    if (tt_bound == BOUND_EXACT) return tt_score;
    if (tt_bound == BOUND_LOWER && tt_score >= beta) return tt_score;
    if (tt_bound == BOUND_UPPER && tt_score < beta) return tt_score;
}

/* Inter-Table QTT Seeding: On Mainline TT Miss, Probe QTT strictly for Move Candidate */
if (!tt_hit || tt_move == MOVE_NONE) {
    uint16_t qtt_move = MOVE_NONE;
    int16_t qtt_dummy_score = 0;
    int16_t qtt_dummy_eval = 0;
    int8_t qtt_dummy_depth = 0;
    uint8_t qtt_dummy_bound = BOUND_NONE;

    bool qtt_hit = PLAYER(octopssp_qtt_probe)(
        st->zobrist, &qtt_move, &qtt_dummy_score, &qtt_dummy_eval, &qtt_dummy_depth, &qtt_dummy_bound, tt_generation
    );

    if (qtt_hit) {
        ss->stats.qtt_hits++;
        if (qtt_move != MOVE_NONE) {
            tt_move = qtt_move; /* Extract move strictly for Stage 1 seeding; ignore QTT score/bounds */
        }
    }
}

int16_t static_eval;
if (tt_hit) {
    static_eval = tt_static_eval;
} else {
    static_eval = PLAYER(octopssp_eval_position)(brd, st);
    ss->stats.nnue_evals++;
}

/* 3b. Reverse Futility Pruning (RFP / Static Null-Move Pruning) */
if (curr_ply > 0 &&
    depth <= RFP_MAX_DEPTH &&
    brd->checkers == 0ULL &&
    beta > -SCORE_MATE + MAX_SEARCH_DEPTH &&
    beta < SCORE_MATE - MAX_SEARCH_DEPTH &&
    (int32_t)static_eval - (int32_t)RFP_MARGIN * depth >= (int32_t)beta) {
    return static_eval;
}

/* 4. Null-Move Pruning (NMP) */
bitboard non_pawns = brd->PLAYER(knights) | brd->PLAYER(bishops) | brd->PLAYER(rooks) | brd->PLAYER(queens);
if (depth >= 3 && brd->checkers == 0ULL && static_eval >= beta && non_pawns != 0ULL && st->plies_from_null > 0) {
    int reduction = 3 + (depth / 6);
    state_info_t null_st;
    octopssp_state_init(&null_st);
    null_st.previous = st;
    null_st.zobrist = st->zobrist;
    null_st.halfmove_clock = st->halfmove_clock + 1;
    null_st.game_ply = st->game_ply + 1;
    null_st.plies_from_null = 0;
    null_st.castling_rights = st->castling_rights;

    ss->ply = curr_ply + 1;
    int16_t null_score = -OPPONENT(octopssp_mtd_search)(brd, &null_st, ss, -(beta - 1), depth - 1 - reduction);
    ss->ply = curr_ply;

    if (atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
        return 0;
    }

    if (null_score >= beta) {
        return null_score >= SCORE_MATE ? beta : null_score;
    }
}

/* 5. Initialize MovePicker & Candidate Tracking */
move_picker_t picker;
uint16_t move = MOVE_NONE;
int legal_searched = 0;
int16_t best_score = -SCORE_INFINITE;
uint16_t best_move = MOVE_NONE;

/* 6. Stage 1 Execution: Search Primary Hash Candidate Move */
if (tt_move != MOVE_NONE) {
    if (!PLAYER(octopssp_leaves_king_in_check)(brd, tt_move)) {
        state_info_t next_st;
        octopssp_state_init(&next_st);
        next_st.previous = st;

        PLAYER(octopssp_make_move)(brd, tt_move, &next_st, st);
        ss->ply = curr_ply + 1;
        int16_t score = -OPPONENT(octopssp_mtd_search)(brd, &next_st, ss, -(beta - 1), depth - 1);
        ss->ply = curr_ply;
        PLAYER(octopssp_unmake_move)(brd, tt_move, &next_st);

        if (atomic_load_explicit(&g_octopssp_stop_search, memory_order_relaxed)) {
            return 0;
        }

        legal_searched++;
        best_score = score;
        best_move = tt_move;

        /* Triangular PV Update for Stage 1 Move */
        ss->pv_table[curr_ply][0] = tt_move;
        if (ss->pv_length[curr_ply + 1] > 0) {
            memcpy(&ss->pv_table[curr_ply][1], &ss->pv_table[curr_ply + 1][0],
                   ss->pv_length[curr_ply + 1] * sizeof(uint16_t));
        }
        ss->pv_length[curr_ply] = ss->pv_length[curr_ply + 1] + 1;

        if (score >= beta) {
            ss->stats.stage1_cutoffs++;
            PLAYER(octopssp_tt_write)(
                st->zobrist, tt_move, score, static_eval, (int8_t)depth, BOUND_LOWER, tt_generation
            );
            return score;
        }
    }
}
