/* ========================================================================= */
/* src/octopssp/templates/attack_tmpl.h - Color-Specialized Attack Updater  */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* Note: Intended for perspective macro expansion via macro_utils.h         */
/* ========================================================================= */

static inline void PLAYER(octopssp_update_attack_bitboards)(board_t* brd) {
    if (!brd) return;

    /* 1. Pawns: 2-Shift Bitwise Parallel Attacks */
#if PLAYER_COLOR == white
    brd->pawns_attacks_white = ((brd->pawns_white & ~0x0101010101010101ULL) << 7) |
                               ((brd->pawns_white & ~0x8080808080808080ULL) << 9);
#else
    brd->pawns_attacks_black = ((brd->pawns_black & ~0x8080808080808080ULL) >> 7) |
                               ((brd->pawns_black & ~0x0101010101010101ULL) >> 9);
#endif

    /* 2. Knights: Bit-Scan Loop over Table Lookups */
    brd->PLAYER(knights_attacks) = 0ULL;
    bitboard_t knights = brd->PLAYER(knights);
    while (knights) {
        uint32_t sq = octopssp_tzcnt_u64(knights);
        brd->PLAYER(knights_attacks) |= knight_attacks[sq];
        knights = octopssp_blsr_u64(knights);
    }

    /* 3. King: Direct Table Lookup */
    bitboard_t king_bb = brd->PLAYER(king);
    brd->PLAYER(king_attacks) = king_bb ? king_attacks[octopssp_tzcnt_u64(king_bb)] : 0ULL;

    /* 4. Bishops: Rotated Line Slicing */
    brd->PLAYER(bishops_attacks) = 0ULL;
    bitboard_t bishops = brd->PLAYER(bishops);
    while (bishops) {
        uint32_t sq = octopssp_tzcnt_u64(bishops);
        brd->PLAYER(bishops_attacks) |= bishop_attacks(sq, brd);
        bishops = octopssp_blsr_u64(bishops);
    }

    /* 5. Rooks: Rotated Line Slicing */
    brd->PLAYER(rooks_attacks) = 0ULL;
    bitboard_t rooks = brd->PLAYER(rooks);
    while (rooks) {
        uint32_t sq = octopssp_tzcnt_u64(rooks);
        brd->PLAYER(rooks_attacks) |= rook_attacks(sq, brd);
        rooks = octopssp_blsr_u64(rooks);
    }

    /* 6. Queens: Rotated Line Slicing */
    brd->PLAYER(queens_attacks) = 0ULL;
    bitboard_t queens = brd->PLAYER(queens);
    while (queens) {
        uint32_t sq = octopssp_tzcnt_u64(queens);
        brd->PLAYER(queens_attacks) |= queen_attacks(sq, brd);
        queens = octopssp_blsr_u64(queens);
    }

    /* 7. Combined Attack Coverage */
    brd->PLAYER(all_attacks) = brd->PLAYER(pawns_attacks)   |
                               brd->PLAYER(knights_attacks) |
                               brd->PLAYER(bishops_attacks) |
                               brd->PLAYER(rooks_attacks)   |
                               brd->PLAYER(queens_attacks)  |
                               brd->PLAYER(king_attacks);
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
