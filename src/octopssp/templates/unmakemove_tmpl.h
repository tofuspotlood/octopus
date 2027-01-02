/* ========================================================================= */
/* src/octopssp/templates/unmakemove_tmpl.h - Color-Specialized Unmake Move  */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* Note: Intended for perspective macro expansion via macro_utils.h         */
/* ========================================================================= */

void PLAYER(octopssp_unmake_move)(board_t* brd, uint16_t move, const state_info_t* st) {
    if (!brd || !st || move == MOVE_NONE) return;

    square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
    square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
    uint8_t  flags   = UNPACK_MOVE_FLAGS(move);

    bitboard_t from_bb = (1ULL << from_sq);
    bitboard_t to_bb   = (1ULL << to_sq);
    bitboard_t from_to_bb = from_bb | to_bb;

    /* 1. Identify Moving Piece Type from dirty_log */
    piece_type_t moving_piece = st->dirty_log.piece[0];

    /* 2. Revert Primary Piece Movement & Promotions */
    if (flags < FLAG_PROMOTION_KNIGHT || flags > FLAG_PROMOTION_QUEEN) {
        if (moving_piece == PIECE_TYPE_PAWN) {
            brd->PLAYER(pawns) ^= from_to_bb;
        } else if (moving_piece < PIECE_TYPE_ROOK) {
            /* Low pieces: KNIGHT (2) or BISHOP (3) */
            if (moving_piece == PIECE_TYPE_KNIGHT) {
                brd->PLAYER(knights) ^= from_to_bb;
            } else {
                brd->PLAYER(bishops) ^= from_to_bb;
            }
        } else {
            /* High pieces: ROOK (4), QUEEN (5), or KING (6) */
            if (moving_piece == PIECE_TYPE_ROOK) {
                brd->PLAYER(rooks) ^= from_to_bb;
            } else if (moving_piece == PIECE_TYPE_QUEEN) {
                brd->PLAYER(queens) ^= from_to_bb;
            } else {
                brd->PLAYER(king) ^= from_to_bb;
            }
        }

        brd->PLAYER(all_pieces) ^= from_to_bb;
    } else {
        /* Revert Promotion */
        brd->PLAYER(pawns) |= from_bb;

        if (flags == FLAG_PROMOTION_QUEEN) {
            brd->PLAYER(queens) ^= to_bb;
        } else if (flags < FLAG_PROMOTION_ROOK) {
            /* Low underpromotions: KNIGHT (1) or BISHOP (2) */
            if (flags == FLAG_PROMOTION_KNIGHT) {
                brd->PLAYER(knights) ^= to_bb;
            } else {
                brd->PLAYER(bishops) ^= to_bb;
            }
        } else {
            /* High underpromotion: ROOK (3) */
            brd->PLAYER(rooks) ^= to_bb;
        }

        brd->PLAYER(all_pieces) ^= from_to_bb;
    }

    /* 3. Revert Captures (Standard Captures & En Passant) */
    if (st->captured_piece != PIECE_TYPE_NONE) {
        square_t cap_sq = to_sq;
        if (flags == FLAG_EN_PASSANT) {
            cap_sq = PLAYER(EP_CAP_SQ)(to_sq);
        }
        bitboard_t cap_bb = (1ULL << cap_sq);

        if (st->captured_piece == PIECE_TYPE_PAWN) {
            brd->OPPONENT(pawns) |= cap_bb;
        } else if (st->captured_piece == PIECE_TYPE_QUEEN) {
            brd->OPPONENT(queens) |= cap_bb;
        } else if (st->captured_piece < PIECE_TYPE_ROOK) {
            /* Low minor pieces: KNIGHT (2) or BISHOP (3) */
            if (st->captured_piece == PIECE_TYPE_KNIGHT) {
                brd->OPPONENT(knights) |= cap_bb;
            } else {
                brd->OPPONENT(bishops) |= cap_bb;
            }
        } else {
            /* High major piece: ROOK (4) */
            brd->OPPONENT(rooks) |= cap_bb;
        }

        brd->OPPONENT(all_pieces) |= cap_bb;

        if (flags == FLAG_EN_PASSANT) {
            brd->file_pieces ^= file_lomask[cap_sq];
            brd->a1h8_pieces ^= a1h8_lomask[cap_sq];
            brd->a8h1_pieces ^= a8h1_lomask[cap_sq];
        }
    }

    /* 4. Revert Special Castling Rook Movements */
    if (flags == FLAG_CASTLE_SHORT) {
        square_t rfrom = PLAYER(ROOK_FROM_SHORT), rto = PLAYER(ROOK_TO_SHORT);
        bitboard_t r_bb = (1ULL << rfrom) | (1ULL << rto);
        brd->PLAYER(rooks) ^= r_bb;
        brd->PLAYER(all_pieces) ^= r_bb;
        brd->file_pieces ^= file_lomask[rfrom] ^ file_lomask[rto];
        brd->a1h8_pieces ^= a1h8_lomask[rfrom] ^ a1h8_lomask[rto];
        brd->a8h1_pieces ^= a8h1_lomask[rfrom] ^ a8h1_lomask[rto];
    } else if (flags == FLAG_CASTLE_LONG) {
        square_t rfrom = PLAYER(ROOK_FROM_LONG), rto = PLAYER(ROOK_TO_LONG);
        bitboard_t r_bb = (1ULL << rfrom) | (1ULL << rto);
        brd->PLAYER(rooks) ^= r_bb;
        brd->PLAYER(all_pieces) ^= r_bb;
        brd->file_pieces ^= file_lomask[rfrom] ^ file_lomask[rto];
        brd->a1h8_pieces ^= a1h8_lomask[rfrom] ^ a1h8_lomask[rto];
        brd->a8h1_pieces ^= a8h1_lomask[rfrom] ^ a8h1_lomask[rto];
    }

    /* 5. Master Occupancies & Rotated Line Slicing Synchronization */
    brd->all_pieces = brd->all_pieces_white | brd->all_pieces_black;

    if (st->captured_piece != PIECE_TYPE_NONE && flags != FLAG_EN_PASSANT) {
        brd->file_pieces ^= file_lomask[from_sq];
        brd->a1h8_pieces ^= a1h8_lomask[from_sq];
        brd->a8h1_pieces ^= a8h1_lomask[from_sq];
    } else {
        brd->file_pieces ^= file_lomask[from_sq] ^ file_lomask[to_sq];
        brd->a1h8_pieces ^= a1h8_lomask[from_sq] ^ a1h8_lomask[to_sq];
        brd->a8h1_pieces ^= a8h1_lomask[from_sq] ^ a8h1_lomask[to_sq];
    }

    /* 6. Attack Bitboard, Pin & Checker Synchronization for Restored Board State */
    if (st->attacks_dirty) {
        brd->pawns_attacks_white   = st->saved_pawns_attacks_white;
        brd->knights_attacks_white = st->saved_knights_attacks_white;
        brd->bishops_attacks_white = st->saved_bishops_attacks_white;
        brd->rooks_attacks_white   = st->saved_rooks_attacks_white;
        brd->queens_attacks_white  = st->saved_queens_attacks_white;
        brd->king_attacks_white    = st->saved_king_attacks_white;
        brd->all_attacks_white     = st->saved_all_attacks_white;

        brd->pawns_attacks_black   = st->saved_pawns_attacks_black;
        brd->knights_attacks_black = st->saved_knights_attacks_black;
        brd->bishops_attacks_black = st->saved_bishops_attacks_black;
        brd->rooks_attacks_black   = st->saved_rooks_attacks_black;
        brd->queens_attacks_black  = st->saved_queens_attacks_black;
        brd->king_attacks_black    = st->saved_king_attacks_black;
        brd->all_attacks_black     = st->saved_all_attacks_black;
    }

    brd->pinned_pieces = 0ULL;
    for (int s = 0; s < 64; s++) {
        brd->pin_ray[s] = 0ULL;
    }
    octopus_board_update_pins(brd, PLAYER_COLOR_VAL);

    bitboard_t king_bb = brd->PLAYER(king);
    if (king_bb) {
        square_t king_sq = (square_t)octopssp_tzcnt_u64(king_bb);
        if (PLAYER_COLOR_VAL == COLOR_WHITE) {
            brd->checkers = (pawn_attacks_white[king_sq] & brd->pawns_black) |
                            (knight_attacks[king_sq] & brd->knights_black) |
                            (bishop_attacks(king_sq, brd) & (brd->bishops_black | brd->queens_black)) |
                            (rook_attacks(king_sq, brd) & (brd->rooks_black | brd->queens_black));
        } else {
            brd->checkers = (pawn_attacks_black[king_sq] & brd->pawns_white) |
                            (knight_attacks[king_sq] & brd->knights_white) |
                            (bishop_attacks(king_sq, brd) & (brd->bishops_white | brd->queens_white)) |
                            (rook_attacks(king_sq, brd) & (brd->rooks_white | brd->queens_white));
        }
    } else {
        brd->checkers = 0ULL;
    }
}
