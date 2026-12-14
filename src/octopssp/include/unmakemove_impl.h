/* =========================================================================
 * src/octopssp/include/unmakemove_impl.h - Color-Specialized UnmakeMove Impl
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * Note: Intended for perspective macro expansion via macro_utils.h
 * ========================================================================= */

void PLAYER(octopssp_unmake_move)(board_t* brd, uint16_t move, const state_info_t* st) {
    if (!brd || !st || move == MOVE_NONE) return;

    square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
    square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
    uint8_t  flags   = UNPACK_MOVE_FLAGS(move);

    bitboard_t from_bb = (1ULL << from_sq);
    bitboard_t to_bb   = (1ULL << to_sq);
    bitboard_t from_to_bb = from_bb | to_bb;

    /* 1. Normal Moves & Non-Promotion Captures */
    if (flags < FLAG_PROMOTION_KNIGHT || flags > FLAG_PROMOTION_QUEEN) {
        piece_type_t moving_piece = PIECE_TYPE_NONE;
        if (brd->PLAYER(pawns) & to_bb)        moving_piece = PIECE_TYPE_PAWN;
        else if (brd->PLAYER(knights) & to_bb) moving_piece = PIECE_TYPE_KNIGHT;
        else if (brd->PLAYER(bishops) & to_bb) moving_piece = PIECE_TYPE_BISHOP;
        else if (brd->PLAYER(rooks) & to_bb)   moving_piece = PIECE_TYPE_ROOK;
        else if (brd->PLAYER(queens) & to_bb)  moving_piece = PIECE_TYPE_QUEEN;
        else if (brd->PLAYER(king) & to_bb)    moving_piece = PIECE_TYPE_KING;

        if (moving_piece == PIECE_TYPE_PAWN)        brd->PLAYER(pawns)   ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_KNIGHT) brd->PLAYER(knights) ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_BISHOP) brd->PLAYER(bishops) ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_ROOK)   brd->PLAYER(rooks)   ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_QUEEN)  brd->PLAYER(queens)  ^= from_to_bb;
        else if (moving_piece == PIECE_TYPE_KING)   brd->PLAYER(king)    ^= from_to_bb;

        brd->PLAYER(all_pieces) ^= from_to_bb;

        /* Restore captured piece (standard non-EP capture) */
        if (st->captured_piece != PIECE_TYPE_NONE && flags != FLAG_EN_PASSANT) {
            if (st->captured_piece == PIECE_TYPE_PAWN)        brd->OPPONENT(pawns)   |= to_bb;
            else if (st->captured_piece == PIECE_TYPE_KNIGHT) brd->OPPONENT(knights) |= to_bb;
            else if (st->captured_piece == PIECE_TYPE_BISHOP) brd->OPPONENT(bishops) |= to_bb;
            else if (st->captured_piece == PIECE_TYPE_ROOK)   brd->OPPONENT(rooks)   |= to_bb;
            else if (st->captured_piece == PIECE_TYPE_QUEEN)  brd->OPPONENT(queens)  |= to_bb;

            brd->OPPONENT(all_pieces) |= to_bb;
        }
    } else {
        /* 2. Promotion Reversal */
        piece_type_t promo_piece = PIECE_TYPE_QUEEN;
        if (flags == FLAG_PROMOTION_KNIGHT)      promo_piece = PIECE_TYPE_KNIGHT;
        else if (flags == FLAG_PROMOTION_BISHOP) promo_piece = PIECE_TYPE_BISHOP;
        else if (flags == FLAG_PROMOTION_ROOK)   promo_piece = PIECE_TYPE_ROOK;
        else if (flags == FLAG_PROMOTION_QUEEN)  promo_piece = PIECE_TYPE_QUEEN;

        if (promo_piece == PIECE_TYPE_KNIGHT)      brd->PLAYER(knights) ^= to_bb;
        else if (promo_piece == PIECE_TYPE_BISHOP) brd->PLAYER(bishops) ^= to_bb;
        else if (promo_piece == PIECE_TYPE_ROOK)   brd->PLAYER(rooks)   ^= to_bb;
        else if (promo_piece == PIECE_TYPE_QUEEN)  brd->PLAYER(queens)  ^= to_bb;

        brd->PLAYER(pawns) |= from_bb;
        brd->PLAYER(all_pieces) ^= from_to_bb;

        if (st->captured_piece != PIECE_TYPE_NONE) {
            if (st->captured_piece == PIECE_TYPE_PAWN)        brd->OPPONENT(pawns)   |= to_bb;
            else if (st->captured_piece == PIECE_TYPE_KNIGHT) brd->OPPONENT(knights) |= to_bb;
            else if (st->captured_piece == PIECE_TYPE_BISHOP) brd->OPPONENT(bishops) |= to_bb;
            else if (st->captured_piece == PIECE_TYPE_ROOK)   brd->OPPONENT(rooks)   |= to_bb;
            else if (st->captured_piece == PIECE_TYPE_QUEEN)  brd->OPPONENT(queens)  |= to_bb;

            brd->OPPONENT(all_pieces) |= to_bb;
        }
    }

    /* 3. Special Move Rule Reversals */
    if (flags == FLAG_EN_PASSANT) {
#if PLAYER_COLOR == white
        square_t cap_sq = to_sq - 8;
#else
        square_t cap_sq = to_sq + 8;
#endif
        bitboard_t cap_bb = (1ULL << cap_sq);

        brd->OPPONENT(pawns) |= cap_bb;
        brd->OPPONENT(all_pieces) |= cap_bb;

        brd->file_pieces ^= file_lomask[cap_sq];
        brd->a1h8_pieces ^= a1h8_lomask[cap_sq];
        brd->a8h1_pieces ^= a8h1_lomask[cap_sq];
    } else if (flags == FLAG_CASTLE_SHORT) {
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
    }

    /* 4. Master Occupancies & Rotated Line Slicing Synchronization */
    brd->all_pieces = brd->all_pieces_white | brd->all_pieces_black;
    brd->file_pieces ^= file_lomask[from_sq] ^ file_lomask[to_sq];
    brd->a1h8_pieces ^= a1h8_lomask[from_sq] ^ a1h8_lomask[to_sq];
    brd->a8h1_pieces ^= a8h1_lomask[from_sq] ^ a8h1_lomask[to_sq];
}

