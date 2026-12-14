/* ========================================================================= */
/* src/octopssp/include/attack_impl.h - Color-Specialized Attack Updater    */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* Note: No include guards here — intended for multiple inclusion.          */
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
