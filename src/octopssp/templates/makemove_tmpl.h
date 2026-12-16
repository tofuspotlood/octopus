/* ========================================================================= */
/* src/octopssp/templates/makemove_tmpl.h - Color-Specialized MakeMove Impl  */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* Note: Intended for perspective macro expansion via macro_utils.h         */
/* ========================================================================= */

#ifndef CASTLING_RIGHTS_MASK_DEFINED
#define CASTLING_RIGHTS_MASK_DEFINED
static const uint8_t castling_rights_mask[64] = {
    13, 15, 15, 15, 12, 15, 15, 14,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
     7, 15, 15, 15,  3, 15, 15, 11
};
#endif

void PLAYER(octopssp_make_move)(board_t* brd, uint16_t move, state_info_t* st, state_info_t* prev_st) {
    if (!brd || !st || move == MOVE_NONE) return;

    square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
    square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
    uint8_t  flags   = UNPACK_MOVE_FLAGS(move);

    bitboard_t from_bb = (1ULL << from_sq);
    bitboard_t to_bb   = (1ULL << to_sq);

    /* 1. Stack Linkage & History Preservation */
    st->previous        = prev_st;
    st->castling_rights = prev_st ? prev_st->castling_rights : 0x0F;
    st->en_passant_sq   = SQ_NONE;
    st->halfmove_clock  = prev_st ? (prev_st->halfmove_clock + 1) : 0;
    st->game_ply        = prev_st ? (prev_st->game_ply + 1) : 0;
    st->plies_from_null = prev_st ? (prev_st->plies_from_null + 1) : 0;
    st->zobrist         = prev_st ? prev_st->zobrist : 0ULL;
    st->pawn_key        = prev_st ? prev_st->pawn_key : 0ULL;
    st->non_pawn_key    = prev_st ? prev_st->non_pawn_key : 0ULL;
    st->captured_piece  = PIECE_TYPE_NONE;
    st->dirty_log.dirty_num = 0;

    /* 2. Identify Moving Piece Type */
    piece_type_t moving_piece = PIECE_TYPE_NONE;
    if (brd->PLAYER(pawns) & from_bb)        moving_piece = PIECE_TYPE_PAWN;
    else if (brd->PLAYER(knights) & from_bb) moving_piece = PIECE_TYPE_KNIGHT;
    else if (brd->PLAYER(bishops) & from_bb) moving_piece = PIECE_TYPE_BISHOP;
    else if (brd->PLAYER(rooks) & from_bb)   moving_piece = PIECE_TYPE_ROOK;
    else if (brd->PLAYER(queens) & from_bb)  moving_piece = PIECE_TYPE_QUEEN;
    else if (brd->PLAYER(king) & from_bb)    moving_piece = PIECE_TYPE_KING;

    if (moving_piece == PIECE_TYPE_PAWN) {
        st->halfmove_clock = 0;
    }

    /* 3. Capture Processing */
    square_t cap_sq = to_sq;
    bitboard_t cap_bb = to_bb;

    if (flags == FLAG_EN_PASSANT) {
#if PLAYER_COLOR == white
        cap_sq = to_sq - 8;
#else
        cap_sq = to_sq + 8;
#endif
        cap_bb = (1ULL << cap_sq);
        st->captured_piece = PIECE_TYPE_PAWN;
        st->halfmove_clock = 0;
        brd->OPPONENT(pawns) ^= cap_bb;
        brd->OPPONENT(all_pieces) ^= cap_bb;
        brd->file_pieces ^= file_lomask[cap_sq];
        brd->a1h8_pieces ^= a1h8_lomask[cap_sq];
        brd->a8h1_pieces ^= a8h1_lomask[cap_sq];
    } else if (to_bb & brd->OPPONENT(all_pieces)) {
        if (brd->OPPONENT(pawns) & to_bb)        st->captured_piece = PIECE_TYPE_PAWN;
        else if (brd->OPPONENT(knights) & to_bb) st->captured_piece = PIECE_TYPE_KNIGHT;
        else if (brd->OPPONENT(bishops) & to_bb) st->captured_piece = PIECE_TYPE_BISHOP;
        else if (brd->OPPONENT(rooks) & to_bb)   st->captured_piece = PIECE_TYPE_ROOK;
        else if (brd->OPPONENT(queens) & to_bb)  st->captured_piece = PIECE_TYPE_QUEEN;

        st->halfmove_clock = 0;

        if (st->captured_piece == PIECE_TYPE_PAWN)        brd->OPPONENT(pawns)   ^= to_bb;
        else if (st->captured_piece == PIECE_TYPE_KNIGHT) brd->OPPONENT(knights) ^= to_bb;
        else if (st->captured_piece == PIECE_TYPE_BISHOP) brd->OPPONENT(bishops) ^= to_bb;
        else if (st->captured_piece == PIECE_TYPE_ROOK)   brd->OPPONENT(rooks)   ^= to_bb;
        else if (st->captured_piece == PIECE_TYPE_QUEEN)  brd->OPPONENT(queens)  ^= to_bb;

        brd->OPPONENT(all_pieces) ^= to_bb;
    }

    /* 4. Execute Primary Piece Movement */
    bitboard_t from_to_bb = from_bb | to_bb;

    if (flags < FLAG_PROMOTION_KNIGHT || flags > FLAG_PROMOTION_QUEEN) {
        if (moving_piece == PIECE_TYPE_PAWN)        brd->PLAYER(pawns)   ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_KNIGHT) brd->PLAYER(knights) ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_BISHOP) brd->PLAYER(bishops) ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_ROOK)   brd->PLAYER(rooks)   ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_QUEEN)  brd->PLAYER(queens)  ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_KING)   brd->PLAYER(king)    ^= from_to_bb;

        brd->PLAYER(all_pieces) ^= from_to_bb;

        st->dirty_log.piece[0] = moving_piece;
        st->dirty_log.from_sq[0] = from_sq;
        st->dirty_log.to_sq[0] = to_sq;
        st->dirty_log.dirty_num = 1;

        if (st->captured_piece != PIECE_TYPE_NONE) {
            st->dirty_log.piece[1] = st->captured_piece;
            st->dirty_log.from_sq[1] = cap_sq;
            st->dirty_log.to_sq[1] = SQ_NONE;
            st->dirty_log.dirty_num = 2;
        }
    } else {
        /* Promotion Handling */
        brd->PLAYER(pawns) ^= from_bb;

        piece_type_t promo_piece = PIECE_TYPE_QUEEN;
        if (flags == FLAG_PROMOTION_KNIGHT)      promo_piece = PIECE_TYPE_KNIGHT;
        else if (flags == FLAG_PROMOTION_BISHOP) promo_piece = PIECE_TYPE_BISHOP;
        else if (flags == FLAG_PROMOTION_ROOK)   promo_piece = PIECE_TYPE_ROOK;
        else if (flags == FLAG_PROMOTION_QUEEN)  promo_piece = PIECE_TYPE_QUEEN;

        if (promo_piece == PIECE_TYPE_KNIGHT)      brd->PLAYER(knights) |= to_bb;
        else if (promo_piece == PIECE_TYPE_BISHOP) brd->PLAYER(bishops) |= to_bb;
        else if (promo_piece == PIECE_TYPE_ROOK)   brd->PLAYER(rooks)   |= to_bb;
        else if (promo_piece == PIECE_TYPE_QUEEN)  brd->PLAYER(queens)  |= to_bb;

        brd->PLAYER(all_pieces) ^= from_to_bb;

        st->dirty_log.piece[0] = PIECE_TYPE_PAWN;
        st->dirty_log.from_sq[0] = from_sq;
        st->dirty_log.to_sq[0] = SQ_NONE;

        st->dirty_log.piece[1] = promo_piece;
        st->dirty_log.from_sq[1] = SQ_NONE;
        st->dirty_log.to_sq[1] = to_sq;
        st->dirty_log.dirty_num = 2;

        if (st->captured_piece != PIECE_TYPE_NONE) {
            st->dirty_log.piece[2] = st->captured_piece;
            st->dirty_log.from_sq[2] = to_sq;
            st->dirty_log.to_sq[2] = SQ_NONE;
            st->dirty_log.dirty_num = 3;
        }
    }

    /* 5. Special Castling Rook Movements */
    if (flags == FLAG_CASTLE_SHORT) {
#if PLAYER_COLOR == white
        square_t rfrom = SQ_H1, rto = SQ_F1;
#else
        square_t rfrom = SQ_H8, rto = SQ_F8;
#endif
        bitboard_t r_bb = (1ULL << rfrom) | (1ULL << rto);
        brd->PLAYER(rooks) ^= r_bb;
        brd->PLAYER(all_pieces) ^= r_bb;
        brd->file_pieces ^= file_lomask[rfrom] ^ file_lomask[rto];
        brd->a1h8_pieces ^= a1h8_lomask[rfrom] ^ a1h8_lomask[rto];
        brd->a8h1_pieces ^= a8h1_lomask[rfrom] ^ a8h1_lomask[rto];

        st->dirty_log.piece[1] = PIECE_TYPE_ROOK;
        st->dirty_log.from_sq[1] = rfrom;
        st->dirty_log.to_sq[1] = rto;
        st->dirty_log.dirty_num = 2;
    } else if (flags == FLAG_CASTLE_LONG) {
#if PLAYER_COLOR == white
        square_t rfrom = SQ_A1, rto = SQ_D1;
#else
        square_t rfrom = SQ_A8, rto = SQ_D8;
#endif
        bitboard_t r_bb = (1ULL << rfrom) | (1ULL << rto);
        brd->PLAYER(rooks) ^= r_bb;
        brd->PLAYER(all_pieces) ^= r_bb;
        brd->file_pieces ^= file_lomask[rfrom] ^ file_lomask[rto];
        brd->a1h8_pieces ^= a1h8_lomask[rfrom] ^ a1h8_lomask[rto];
        brd->a8h1_pieces ^= a8h1_lomask[rfrom] ^ a8h1_lomask[rto];

        st->dirty_log.piece[1] = PIECE_TYPE_ROOK;
        st->dirty_log.from_sq[1] = rfrom;
        st->dirty_log.to_sq[1] = rto;
        st->dirty_log.dirty_num = 2;
    }

    /* 6. Double Pawn Push En Passant Target */
    if (moving_piece == PIECE_TYPE_PAWN) {
        int diff = (int)to_sq - (int)from_sq;
        if (diff == 16 || diff == -16) {
            st->en_passant_sq = (square_t)((from_sq + to_sq) / 2);
        }
    }

    /* 7. Master Occupancies & Rotated Line Slicing Updates */
    brd->all_pieces = brd->all_pieces_white | brd->all_pieces_black;

    if (flags == FLAG_EN_PASSANT) {
        /* cap_sq handled in Section 3; update from_sq and to_sq here */
        brd->file_pieces ^= file_lomask[from_sq] ^ file_lomask[to_sq];
        brd->a1h8_pieces ^= a1h8_lomask[from_sq] ^ a1h8_lomask[to_sq];
        brd->a8h1_pieces ^= a8h1_lomask[from_sq] ^ a8h1_lomask[to_sq];
    } else if (st->captured_piece != PIECE_TYPE_NONE) {
        /* Standard Capture: from_sq (1->0), to_sq (1->1, no net change at to_sq) */
        brd->file_pieces ^= file_lomask[from_sq];
        brd->a1h8_pieces ^= a1h8_lomask[from_sq];
        brd->a8h1_pieces ^= a8h1_lomask[from_sq];
    } else {
        /* Quiet Move: from_sq (1->0), to_sq (0->1) */
        brd->file_pieces ^= file_lomask[from_sq] ^ file_lomask[to_sq];
        brd->a1h8_pieces ^= a1h8_lomask[from_sq] ^ a1h8_lomask[to_sq];
        brd->a8h1_pieces ^= a8h1_lomask[from_sq] ^ a8h1_lomask[to_sq];
    }

    /* 8. Update Castling Rights Mask */
    st->castling_rights &= (castling_rights_mask[from_sq] & castling_rights_mask[to_sq]);
}

bool PLAYER(octopssp_leaves_king_in_check)(const board_t* brd, uint16_t move, const state_info_t* st) {
    if (!brd || move == MOVE_NONE) return false;

    square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
    square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
    uint8_t  flags   = UNPACK_MOVE_FLAGS(move);

    bitboard_t from_bb = (1ULL << from_sq);
    bitboard_t king_bb = brd->PLAYER(king);
    square_t   king_sq = king_bb ? (square_t)octopssp_tzcnt_u64(king_bb) : SQ_NONE;

    /* Fast Path (~90% of moves): Unpinned piece, not in check, not en passant, not king move */
    if (from_sq != king_sq && st && !st->checkers && flags != FLAG_EN_PASSANT) {
        if (!(from_bb & st->pinned_pieces)) {
            return false;
        }
        /* Pinned piece check: must step along king-to-pinner ray mask */
        return ((1ULL << to_sq) & st->pin_ray[from_sq]) == 0ULL;
    }

    /* King Move / Check / En-Passant Evaluation */
    square_t current_king_sq = (from_sq == king_sq) ? to_sq : king_sq;

    bitboard_t spec_all = (brd->all_pieces ^ from_bb) | (1ULL << to_sq);
    bitboard_t spec_opp_all = brd->OPPONENT(all_pieces) & ~(1ULL << to_sq);

    if (flags == FLAG_EN_PASSANT) {
#if PLAYER_COLOR == white
        square_t ep_cap = to_sq - 8;
#else
        square_t ep_cap = to_sq + 8;
#endif
        spec_all &= ~(1ULL << ep_cap);
        spec_opp_all &= ~(1ULL << ep_cap);
    }

    /* Check for opponent pawn attacks against current_king_sq */
#if PLAYER_COLOR == white
    bitboard_t opp_pawns = brd->pawns_black & spec_opp_all;
    if (pawn_attacks_white[current_king_sq] & opp_pawns) return true;
#else
    bitboard_t opp_pawns = brd->pawns_white & spec_opp_all;
    if (pawn_attacks_black[current_king_sq] & opp_pawns) return true;
#endif

    /* Check for opponent knight attacks */
    bitboard_t opp_knights = brd->OPPONENT(knights) & spec_opp_all;
    if (knight_attacks[current_king_sq] & opp_knights) return true;

    /* Check for opponent king attacks */
    bitboard_t opp_king = brd->OPPONENT(king) & spec_opp_all;
    if (king_attacks[current_king_sq] & opp_king) return true;

    /* Check for opponent slider attacks (Bishops, Rooks, Queens) */
    bitboard_t opp_bishops_queens = (brd->OPPONENT(bishops) | brd->OPPONENT(queens)) & spec_opp_all;
    if (opp_bishops_queens) {
        board_t temp_brd = *brd;
        temp_brd.all_pieces = spec_all;
        temp_brd.a1h8_pieces = 0ULL;
        temp_brd.a8h1_pieces = 0ULL;
        for (int s = 0; s < 64; s++) {
            if (spec_all & (1ULL << s)) {
                temp_brd.a1h8_pieces |= a1h8_lomask[s];
                temp_brd.a8h1_pieces |= a8h1_lomask[s];
            }
        }
        if (bishop_attacks(current_king_sq, &temp_brd) & opp_bishops_queens) return true;
    }

    bitboard_t opp_rooks_queens = (brd->OPPONENT(rooks) | brd->OPPONENT(queens)) & spec_opp_all;
    if (opp_rooks_queens) {
        board_t temp_brd = *brd;
        temp_brd.all_pieces = spec_all;
        temp_brd.file_pieces = 0ULL;
        for (int s = 0; s < 64; s++) {
            if (spec_all & (1ULL << s)) {
                temp_brd.file_pieces |= file_lomask[s];
            }
        }
        if (rook_attacks(current_king_sq, &temp_brd) & opp_rooks_queens) return true;
    }

    return false;
}
