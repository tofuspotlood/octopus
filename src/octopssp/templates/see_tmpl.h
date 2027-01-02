/* ========================================================================= */
/* src/octopssp/templates/see_tmpl.h                                         */
/* Perspective-Split Static Exchange Evaluation (SEE) Template               */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

bool PLAYER(octopssp_see_ge)(const board_t* brd, uint16_t move, int16_t threshold) {
    uint8_t from_sq = UNPACK_MOVE_FROM(move);
    uint8_t to_sq   = UNPACK_MOVE_TO(move);
    uint8_t flags   = UNPACK_MOVE_FLAGS(move);

    bitboard_t from_bb = (1ULL << from_sq);
    bitboard_t to_bb   = (1ULL << to_sq);

    /* 1. Identify Moving Attacker Piece Type */
    piece_type_t attacker_pt = PIECE_TYPE_NONE;
    if (from_bb & brd->PLAYER(pawns))        attacker_pt = PIECE_TYPE_PAWN;
    else if (from_bb & brd->PLAYER(knights)) attacker_pt = PIECE_TYPE_KNIGHT;
    else if (from_bb & brd->PLAYER(bishops)) attacker_pt = PIECE_TYPE_BISHOP;
    else if (from_bb & brd->PLAYER(rooks))   attacker_pt = PIECE_TYPE_ROOK;
    else if (from_bb & brd->PLAYER(queens))  attacker_pt = PIECE_TYPE_QUEEN;
    else if (from_bb & brd->PLAYER(king))    attacker_pt = PIECE_TYPE_KING;

    /* 2. Identify Captured Victim Piece Type */
    piece_type_t victim_pt = PIECE_TYPE_NONE;
    if (flags == FLAG_EN_PASSANT) {
        victim_pt = PIECE_TYPE_PAWN;
    } else if (to_bb & brd->OPPONENT(pawns))   victim_pt = PIECE_TYPE_PAWN;
    else if (to_bb & brd->OPPONENT(knights)) victim_pt = PIECE_TYPE_KNIGHT;
    else if (to_bb & brd->OPPONENT(bishops)) victim_pt = PIECE_TYPE_BISHOP;
    else if (to_bb & brd->OPPONENT(rooks))   victim_pt = PIECE_TYPE_ROOK;
    else if (to_bb & brd->OPPONENT(queens))  victim_pt = PIECE_TYPE_QUEEN;

    int32_t swap = (int32_t)octopssp_see_piece_value(victim_pt) - (int32_t)threshold;
    int32_t next_victim_val = (int32_t)octopssp_see_piece_value(attacker_pt);

    if (flags >= FLAG_PROMOTION_KNIGHT && flags <= FLAG_PROMOTION_QUEEN) {
        piece_type_t promo_pt = (piece_type_t)(PIECE_TYPE_KNIGHT + (flags - FLAG_PROMOTION_KNIGHT));
        int32_t promo_val = (int32_t)octopssp_see_piece_value(promo_pt);
        swap += promo_val - SEE_VAL_PAWN;
        next_victim_val = promo_val;
    }

    /* Fast-path: even without opponent recapture, gain is below threshold */
    if (swap < 0) {
        return false;
    }

    /* Fast-path: even if opponent recaptures and we stop, gain still meets threshold */
    swap = next_victim_val - swap;
    if (swap <= 0) {
        return true;
    }

    /* 3. Initialize Local Stack Occupancies & Rotated Bitboards for X-Ray Discovery */
    bitboard_t occ      = brd->all_pieces ^ from_bb;
    bitboard_t file_occ = brd->file_pieces ^ file_lomask[from_sq];
    bitboard_t a1h8_occ = brd->a1h8_pieces ^ a1h8_lomask[from_sq];
    bitboard_t a8h1_occ = brd->a8h1_pieces ^ a8h1_lomask[from_sq];

    bitboard_t stm_occ[2];
    stm_occ[0] = brd->PLAYER(all_pieces) ^ from_bb;
    stm_occ[1] = brd->OPPONENT(all_pieces);

    if (flags == FLAG_EN_PASSANT) {
        uint8_t ep_cap_sq = (PLAYER_COLOR_INDEX == 0) ? (uint8_t)(to_sq - 8) : (uint8_t)(to_sq + 8);
        bitboard_t ep_cap_bb = (1ULL << ep_cap_sq);
        occ      ^= ep_cap_bb;
        file_occ ^= file_lomask[ep_cap_sq];
        a1h8_occ ^= a1h8_lomask[ep_cap_sq];
        a8h1_occ ^= a8h1_lomask[ep_cap_sq];
        stm_occ[1] ^= ep_cap_bb;
    }

    const bitboard_t diagonal_sliders =
        brd->bishops_white | brd->queens_white | brd->bishops_black | brd->queens_black;
    const bitboard_t orthogonal_sliders =
        brd->rooks_white | brd->queens_white | brd->rooks_black | brd->queens_black;

    bitboard_t diag_att =
        a1h8_attacks[(a1h8_occ >> a1h8_shr[to_sq]) & a1h8_mask[to_sq]][to_sq] |
        a8h1_attacks[(a8h1_occ >> a8h1_shr[to_sq]) & a8h1_mask[to_sq]][to_sq];
    bitboard_t ortho_att =
        rank_attacks[(occ >> (to_sq & ~7U)) & 0xffU][to_sq] |
        file_attacks[(file_occ >> file_shr[to_sq]) & 0xffU][to_sq];

    bitboard_t attackers =
        (pawn_attacks_black[to_sq] & brd->pawns_white) |
        (pawn_attacks_white[to_sq] & brd->pawns_black) |
        (knight_attacks[to_sq] & (brd->knights_white | brd->knights_black)) |
        (king_attacks[to_sq]   & (brd->king_white    | brd->king_black))    |
        (diag_att  & diagonal_sliders) |
        (ortho_att & orthogonal_sliders);
    attackers &= occ;

    int res = 1;
    int stm = 1; /* Start with opponent's recapture */

    while (1) {
        bitboard_t stm_attackers = attackers & stm_occ[stm];
        if (stm_attackers == 0ULL) {
            break;
        }

        /* Select Least Valuable Attacker (LVA) for active side */
        bitboard_t lsb = 0ULL;
        piece_type_t pt = PIECE_TYPE_NONE;

        bitboard_t bb;
        if ((bb = stm_attackers & (brd->pawns_white | brd->pawns_black)) != 0ULL) {
            pt = PIECE_TYPE_PAWN;
        } else if ((bb = stm_attackers & (brd->knights_white | brd->knights_black)) != 0ULL) {
            pt = PIECE_TYPE_KNIGHT;
        } else if ((bb = stm_attackers & (brd->bishops_white | brd->bishops_black)) != 0ULL) {
            pt = PIECE_TYPE_BISHOP;
        } else if ((bb = stm_attackers & (brd->rooks_white | brd->rooks_black)) != 0ULL) {
            pt = PIECE_TYPE_ROOK;
        } else if ((bb = stm_attackers & (brd->queens_white | brd->queens_black)) != 0ULL) {
            pt = PIECE_TYPE_QUEEN;
        } else {
            pt = PIECE_TYPE_KING;
            bb = stm_attackers;
            /* King cannot capture if opponent still has an attacker defending to_sq */
            if (attackers & stm_occ[stm ^ 1]) {
                break;
            }
        }

        uint32_t att_sq = octopssp_tzcnt_u64(bb);
        lsb = (1ULL << att_sq);

        res ^= 1;
        swap = (int32_t)octopssp_see_piece_value(pt) - 1 - swap;
        if (swap < res) {
            break;
        }

        /* Remove used attacker and reveal any x-ray sliders behind att_sq */
        stm_occ[stm] ^= lsb;
        occ          ^= lsb;
        file_occ     ^= file_lomask[att_sq];
        a1h8_occ     ^= a1h8_lomask[att_sq];
        a8h1_occ     ^= a8h1_lomask[att_sq];

        diag_att =
            a1h8_attacks[(a1h8_occ >> a1h8_shr[to_sq]) & a1h8_mask[to_sq]][to_sq] |
            a8h1_attacks[(a8h1_occ >> a8h1_shr[to_sq]) & a8h1_mask[to_sq]][to_sq];
        ortho_att =
            rank_attacks[(occ >> (to_sq & ~7U)) & 0xffU][to_sq] |
            file_attacks[(file_occ >> file_shr[to_sq]) & 0xffU][to_sq];

        attackers |= (diag_att & diagonal_sliders) | (ortho_att & orthogonal_sliders);
        attackers &= occ;

        stm ^= 1;
    }

    return (res != 0);
}
