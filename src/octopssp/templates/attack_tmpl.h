/* ========================================================================= */
/* src/octopssp/templates/attack_tmpl.h - Color-Specialized Attack Updater  */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* Note: Intended for perspective macro expansion via macro_utils.h         */
/* ========================================================================= */

static inline void PLAYER(octopssp_update_pawn_attacks)(board_t* brd) {
    brd->PLAYER(pawns_attacks) = PLAYER_PAWN_ATTACKS(brd->PLAYER(pawns));
}

static inline void PLAYER(octopssp_update_knight_attacks)(board_t* brd) {
    bitboard_t knights = brd->PLAYER(knights);
    if (!knights) {
        brd->PLAYER(knights_attacks) = 0ULL;
        return;
    }
    uint32_t sq1 = octopssp_tzcnt_u64(knights);
    knights = octopssp_blsr_u64(knights);
    if (!knights) {
        brd->PLAYER(knights_attacks) = knight_attacks[sq1];
        return;
    }
    bitboard_t att = knight_attacks[sq1];
    do {
        uint32_t sq = octopssp_tzcnt_u64(knights);
        att |= knight_attacks[sq];
        knights = octopssp_blsr_u64(knights);
    } while (knights);
    brd->PLAYER(knights_attacks) = att;
}

static inline void PLAYER(octopssp_update_king_attacks)(board_t* brd) {
    /* Layer 4 Invariant 4: Exactly one king per side (popcount == 1). Zero-branching lookup. */
    brd->PLAYER(king_attacks) = king_attacks[octopssp_tzcnt_u64(brd->PLAYER(king))];
}

static inline void PLAYER(octopssp_update_bishop_attacks)(board_t* brd) {
    bitboard_t bishops = brd->PLAYER(bishops);
    if (!bishops) {
        brd->PLAYER(bishops_attacks) = 0ULL;
        return;
    }
    uint32_t sq1 = octopssp_tzcnt_u64(bishops);
    bishops = octopssp_blsr_u64(bishops);
    if (!bishops) {
        brd->PLAYER(bishops_attacks) = bishop_attacks(sq1, brd);
        return;
    }
    bitboard_t att = bishop_attacks(sq1, brd);
    do {
        uint32_t sq = octopssp_tzcnt_u64(bishops);
        att |= bishop_attacks(sq, brd);
        bishops = octopssp_blsr_u64(bishops);
    } while (bishops);
    brd->PLAYER(bishops_attacks) = att;
}

static inline void PLAYER(octopssp_update_rook_attacks)(board_t* brd) {
    bitboard_t rooks = brd->PLAYER(rooks);
    if (!rooks) {
        brd->PLAYER(rooks_attacks) = 0ULL;
        return;
    }
    uint32_t sq1 = octopssp_tzcnt_u64(rooks);
    rooks = octopssp_blsr_u64(rooks);
    if (!rooks) {
        brd->PLAYER(rooks_attacks) = rook_attacks(sq1, brd);
        return;
    }
    bitboard_t att = rook_attacks(sq1, brd);
    do {
        uint32_t sq = octopssp_tzcnt_u64(rooks);
        att |= rook_attacks(sq, brd);
        rooks = octopssp_blsr_u64(rooks);
    } while (rooks);
    brd->PLAYER(rooks_attacks) = att;
}

static inline void PLAYER(octopssp_update_queen_attacks)(board_t* brd) {
    bitboard_t queens = brd->PLAYER(queens);
    if (!queens) {
        brd->PLAYER(queens_attacks) = 0ULL;
        return;
    }
    uint32_t sq1 = octopssp_tzcnt_u64(queens);
    queens = octopssp_blsr_u64(queens);
    if (!queens) {
        brd->PLAYER(queens_attacks) = queen_attacks(sq1, brd);
        return;
    }
    bitboard_t att = queen_attacks(sq1, brd);
    do {
        uint32_t sq = octopssp_tzcnt_u64(queens);
        att |= queen_attacks(sq, brd);
        queens = octopssp_blsr_u64(queens);
    } while (queens);
    brd->PLAYER(queens_attacks) = att;
}

static inline void PLAYER(octopssp_reaggregate_all_attacks)(board_t* brd) {
    brd->PLAYER(all_attacks) = brd->PLAYER(pawns_attacks)   |
                               brd->PLAYER(knights_attacks) |
                               brd->PLAYER(bishops_attacks) |
                               brd->PLAYER(rooks_attacks)   |
                               brd->PLAYER(queens_attacks)  |
                               brd->PLAYER(king_attacks);
}

static inline void PLAYER(octopssp_update_attack_bitboards)(board_t* brd) {
    if (!brd) return;
    PLAYER(octopssp_update_pawn_attacks)(brd);
    PLAYER(octopssp_update_knight_attacks)(brd);
    PLAYER(octopssp_update_king_attacks)(brd);
    PLAYER(octopssp_update_bishop_attacks)(brd);
    PLAYER(octopssp_update_rook_attacks)(brd);
    PLAYER(octopssp_update_queen_attacks)(brd);
    PLAYER(octopssp_reaggregate_all_attacks)(brd);
}

static inline void PLAYER(octopssp_update_attack_bitboards_incremental)(board_t* brd, uint16_t move, const state_info_t* st) {
    if (!brd) return;

    if (move == MOVE_NONE || !st) {
        PLAYER(octopssp_update_attack_bitboards)(brd);
        OPPONENT(octopssp_update_attack_bitboards)(brd);
        return;
    }

    uint8_t flags = UNPACK_MOVE_FLAGS(move);

    /* Complex special moves (Promotions, Castling, En Passant) fall back to full recalculation */
    if (flags == FLAG_CASTLE_SHORT || flags == FLAG_CASTLE_LONG ||
        (flags >= FLAG_PROMOTION_KNIGHT && flags <= FLAG_PROMOTION_QUEEN) ||
        flags == FLAG_EN_PASSANT) {
        PLAYER(octopssp_update_attack_bitboards)(brd);
        OPPONENT(octopssp_update_attack_bitboards)(brd);
        return;
    }

    uint32_t from_sq = UNPACK_MOVE_FROM(move);
    uint32_t to_sq   = UNPACK_MOVE_TO(move);
    bitboard_t move_sq_bb = (1ULL << from_sq) | (1ULL << to_sq);

    piece_type_t moving_piece = st->dirty_log.piece[0];

    /* ----------------------------------------------------------------- */
    /* 1. FRIENDLY MOVING PIECE ATTACK UPDATE                             */
    /* (Pawn Fast-Path + Hierarchical Binary Decision Tree)             */
    /* ----------------------------------------------------------------- */
    if (moving_piece == PIECE_TYPE_PAWN) {
        PLAYER(octopssp_update_pawn_attacks)(brd);
    } else if (moving_piece <= PIECE_TYPE_BISHOP) {
        if (moving_piece == PIECE_TYPE_KNIGHT) {
            PLAYER(octopssp_update_knight_attacks)(brd);
        } else {
            PLAYER(octopssp_update_bishop_attacks)(brd);
        }
    } else {
        if (moving_piece == PIECE_TYPE_ROOK) {
            PLAYER(octopssp_update_rook_attacks)(brd);
        } else if (moving_piece == PIECE_TYPE_QUEEN) {
            PLAYER(octopssp_update_queen_attacks)(brd);
        } else if (moving_piece == PIECE_TYPE_KING) {
            PLAYER(octopssp_update_king_attacks)(brd);
        } else {
            PLAYER(octopssp_update_attack_bitboards)(brd);
        }
    }

    /* ----------------------------------------------------------------- */
    /* 2. SELECTIVE FRIENDLY SLIDER RE-EVALUATION                        */
    /* ----------------------------------------------------------------- */
    if (moving_piece != PIECE_TYPE_BISHOP && brd->PLAYER(bishops) && (move_sq_bb & brd->PLAYER(bishops_attacks))) {
        PLAYER(octopssp_update_bishop_attacks)(brd);
    }
    if (moving_piece != PIECE_TYPE_ROOK && brd->PLAYER(rooks) && (move_sq_bb & brd->PLAYER(rooks_attacks))) {
        PLAYER(octopssp_update_rook_attacks)(brd);
    }
    if (moving_piece != PIECE_TYPE_QUEEN && brd->PLAYER(queens) && (move_sq_bb & brd->PLAYER(queens_attacks))) {
        PLAYER(octopssp_update_queen_attacks)(brd);
    }

    /* ----------------------------------------------------------------- */
    /* 3. SELECTIVE OPPONENT SLIDER RE-EVALUATION                        */
    /* (Tracks opponent_dirty to avoid redundant re-aggregations)        */
    /* ----------------------------------------------------------------- */
    bool opponent_dirty = false;
    piece_type_t captured = st->captured_piece;

    if (captured != PIECE_TYPE_BISHOP && brd->OPPONENT(bishops) && (move_sq_bb & brd->OPPONENT(bishops_attacks))) {
        OPPONENT(octopssp_update_bishop_attacks)(brd);
        opponent_dirty = true;
    }
    if (captured != PIECE_TYPE_ROOK && brd->OPPONENT(rooks) && (move_sq_bb & brd->OPPONENT(rooks_attacks))) {
        OPPONENT(octopssp_update_rook_attacks)(brd);
        opponent_dirty = true;
    }
    if (captured != PIECE_TYPE_QUEEN && brd->OPPONENT(queens) && (move_sq_bb & brd->OPPONENT(queens_attacks))) {
        OPPONENT(octopssp_update_queen_attacks)(brd);
        opponent_dirty = true;
    }

    /* ----------------------------------------------------------------- */
    /* 4. OPPONENT ATTACK MASK REMOVAL ON CAPTURE                        */
    /* ----------------------------------------------------------------- */
    if (captured != PIECE_TYPE_NONE) {
        opponent_dirty = true;
        if (captured == PIECE_TYPE_PAWN) {
            OPPONENT(octopssp_update_pawn_attacks)(brd);
        } else if (captured <= PIECE_TYPE_BISHOP) {
            if (captured == PIECE_TYPE_KNIGHT) {
                OPPONENT(octopssp_update_knight_attacks)(brd);
            } else {
                OPPONENT(octopssp_update_bishop_attacks)(brd);
            }
        } else {
            if (captured == PIECE_TYPE_ROOK) {
                OPPONENT(octopssp_update_rook_attacks)(brd);
            } else if (captured == PIECE_TYPE_QUEEN) {
                OPPONENT(octopssp_update_queen_attacks)(brd);
            } else {
                OPPONENT(octopssp_update_attack_bitboards)(brd);
            }
        }
    }

    /* ----------------------------------------------------------------- */
    /* 5. RE-AGGREGATE ATTACKS (Opponent skipped if untouched)            */
    /* ----------------------------------------------------------------- */
    PLAYER(octopssp_reaggregate_all_attacks)(brd);
    if (opponent_dirty) {
        OPPONENT(octopssp_reaggregate_all_attacks)(brd);
    }
}

/* Friendly Attacks Excluding Current Moving Piece */
static inline bitboard_t PLAYER(knight_other_friendly_attacks)(const board_t* brd, square_t sq) {
    bitboard_t other_knights = brd->PLAYER(knights) ^ (1ULL << sq);
    bitboard_t other_knights_attacks = 0ULL;
    while (other_knights) {
        uint32_t s = octopssp_tzcnt_u64(other_knights);
        other_knights_attacks |= knight_attacks[s];
        other_knights = octopssp_blsr_u64(other_knights);
    }
    return brd->PLAYER(pawns_attacks) |
           other_knights_attacks |
           brd->PLAYER(bishops_attacks) |
           brd->PLAYER(rooks_attacks) |
           brd->PLAYER(queens_attacks) |
           brd->PLAYER(king_attacks);
}

static inline bitboard_t PLAYER(bishop_other_friendly_attacks)(const board_t* brd, square_t sq) {
    bitboard_t other_bishops = brd->PLAYER(bishops) ^ (1ULL << sq);
    bitboard_t other_bishops_attacks = 0ULL;
    while (other_bishops) {
        uint32_t s = octopssp_tzcnt_u64(other_bishops);
        other_bishops_attacks |= bishop_attacks(s, brd);
        other_bishops = octopssp_blsr_u64(other_bishops);
    }
    return brd->PLAYER(pawns_attacks) |
           brd->PLAYER(knights_attacks) |
           other_bishops_attacks |
           brd->PLAYER(rooks_attacks) |
           brd->PLAYER(queens_attacks) |
           brd->PLAYER(king_attacks);
}

static inline bitboard_t PLAYER(rook_other_friendly_attacks)(const board_t* brd, square_t sq) {
    bitboard_t other_rooks = brd->PLAYER(rooks) ^ (1ULL << sq);
    bitboard_t other_rooks_attacks = 0ULL;
    while (other_rooks) {
        uint32_t s = octopssp_tzcnt_u64(other_rooks);
        other_rooks_attacks |= rook_attacks(s, brd);
        other_rooks = octopssp_blsr_u64(other_rooks);
    }
    return brd->PLAYER(pawns_attacks) |
           brd->PLAYER(knights_attacks) |
           brd->PLAYER(bishops_attacks) |
           other_rooks_attacks |
           brd->PLAYER(queens_attacks) |
           brd->PLAYER(king_attacks);
}

static inline bitboard_t PLAYER(queen_other_friendly_attacks)(const board_t* brd, square_t sq) {
    bitboard_t other_queens = brd->PLAYER(queens) ^ (1ULL << sq);
    bitboard_t other_queens_attacks = 0ULL;
    while (other_queens) {
        uint32_t s = octopssp_tzcnt_u64(other_queens);
        other_queens_attacks |= queen_attacks(s, brd);
        other_queens = octopssp_blsr_u64(other_queens);
    }
    return brd->PLAYER(pawns_attacks) |
           brd->PLAYER(knights_attacks) |
           brd->PLAYER(bishops_attacks) |
           brd->PLAYER(rooks_attacks) |
           other_queens_attacks |
           brd->PLAYER(king_attacks);
}

static inline bitboard_t PLAYER(king_other_friendly_attacks)(const board_t* brd) {
    return brd->PLAYER(pawns_attacks) |
           brd->PLAYER(knights_attacks) |
           brd->PLAYER(bishops_attacks) |
           brd->PLAYER(rooks_attacks) |
           brd->PLAYER(queens_attacks);
}
