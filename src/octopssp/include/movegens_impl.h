/* ========================================================================= */
/* src/octopssp/include/movegens_impl.h - Color-Specialized Micro-Generators */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                     */
/* Standard: C11 (-std=c11)                                                 */
/* ========================================================================= */

/* Specialized Friendly Defense Mask Helpers */
static inline bitboard_t PLAYER(king_other_friendly_attacks)(const board_t* brd) {
    return brd->PLAYER(pawns_attacks)   |
           brd->PLAYER(knights_attacks) |
           brd->PLAYER(bishops_attacks) |
           brd->PLAYER(rooks_attacks)   |
           brd->PLAYER(queens_attacks);
}

static inline bitboard_t PLAYER(pawn_other_friendly_attacks)(const board_t* brd, square_t from_sq) {
    bitboard_t other_pawns = brd->PLAYER(pawns) & ~(1ULL << from_sq);
    bitboard_t other_pawns_attacks = 0ULL;
    while (other_pawns) {
        uint32_t sq = octopssp_tzcnt_u64(other_pawns);
        other_pawns_attacks |= PLAYER(pawn_attacks)[sq];
        other_pawns = octopssp_blsr_u64(other_pawns);
    }
    return brd->PLAYER(knights_attacks) |
           brd->PLAYER(bishops_attacks) |
           brd->PLAYER(rooks_attacks)   |
           brd->PLAYER(queens_attacks)  |
           brd->PLAYER(king_attacks)    |
           other_pawns_attacks;
}

static inline bitboard_t PLAYER(knight_other_friendly_attacks)(const board_t* brd, square_t from_sq) {
    bitboard_t other_knights = brd->PLAYER(knights) & ~(1ULL << from_sq);
    bitboard_t other_knights_attacks = 0ULL;
    while (other_knights) {
        uint32_t sq = octopssp_tzcnt_u64(other_knights);
        other_knights_attacks |= knight_attacks[sq];
        other_knights = octopssp_blsr_u64(other_knights);
    }
    return brd->PLAYER(pawns_attacks)   |
           brd->PLAYER(bishops_attacks) |
           brd->PLAYER(rooks_attacks)   |
           brd->PLAYER(queens_attacks)  |
           brd->PLAYER(king_attacks)    |
           other_knights_attacks;
}

static inline bitboard_t PLAYER(bishop_other_friendly_attacks)(const board_t* brd, square_t from_sq) {
    bitboard_t other_bishops = brd->PLAYER(bishops) & ~(1ULL << from_sq);
    bitboard_t other_bishops_attacks = 0ULL;
    while (other_bishops) {
        uint32_t sq = octopssp_tzcnt_u64(other_bishops);
        other_bishops_attacks |= bishop_attacks(sq, brd);
        other_bishops = octopssp_blsr_u64(other_bishops);
    }
    return brd->PLAYER(pawns_attacks)   |
           brd->PLAYER(knights_attacks) |
           brd->PLAYER(rooks_attacks)   |
           brd->PLAYER(queens_attacks)  |
           brd->PLAYER(king_attacks)    |
           other_bishops_attacks;
}

static inline bitboard_t PLAYER(rook_other_friendly_attacks)(const board_t* brd, square_t from_sq) {
    bitboard_t other_rooks = brd->PLAYER(rooks) & ~(1ULL << from_sq);
    bitboard_t other_rooks_attacks = 0ULL;
    while (other_rooks) {
        uint32_t sq = octopssp_tzcnt_u64(other_rooks);
        other_rooks_attacks |= rook_attacks(sq, brd);
        other_rooks = octopssp_blsr_u64(other_rooks);
    }
    return brd->PLAYER(pawns_attacks)   |
           brd->PLAYER(knights_attacks) |
           brd->PLAYER(bishops_attacks) |
           brd->PLAYER(queens_attacks)  |
           brd->PLAYER(king_attacks)    |
           other_rooks_attacks;
}

static inline bitboard_t PLAYER(queen_other_friendly_attacks)(const board_t* brd, square_t from_sq) {
    bitboard_t other_queens = brd->PLAYER(queens) & ~(1ULL << from_sq);
    bitboard_t other_queens_attacks = 0ULL;
    while (other_queens) {
        uint32_t sq = octopssp_tzcnt_u64(other_queens);
        other_queens_attacks |= queen_attacks(sq, brd);
        other_queens = octopssp_blsr_u64(other_queens);
    }
    return brd->PLAYER(pawns_attacks)   |
           brd->PLAYER(knights_attacks) |
           brd->PLAYER(bishops_attacks) |
           brd->PLAYER(rooks_attacks)   |
           brd->PLAYER(king_attacks)    |
           other_queens_attacks;
}

uint16_t PLAYER(octopssp_get_next_move)(move_picker_t* picker, const board_t* brd, state_info_t* st) {
    if (!picker || !brd) return MOVE_NONE;
    (void)st;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"

    /* 63-Element Labeled Computed GOTO Jump Table */
    static const void* const gen_labels[NUM_GENERATORS] = {
        [ 0] = &&PLAYER(label_promote_pawns_black_queens),
        [ 1] = &&PLAYER(label_promote_pawns_black_rooks),
        [ 2] = &&PLAYER(label_promote_pawns_black_bishops),
        [ 3] = &&PLAYER(label_promote_pawns_black_knights),
        [ 4] = &&PLAYER(label_promote_pawns_safe),
        [ 5] = &&PLAYER(label_promote_pawns_neutral),
        [ 6] = &&PLAYER(label_promote_pawns_contested),
        [ 7] = &&PLAYER(label_att_pawns_queens),
        [ 8] = &&PLAYER(label_att_knights_queens),
        [ 9] = &&PLAYER(label_att_bishops_queens),
        [10] = &&PLAYER(label_att_rooks_queens),
        [11] = &&PLAYER(label_att_queens_queens),
        [12] = &&PLAYER(label_att_kings_queens),
        [13] = &&PLAYER(label_att_pawns_rooks),
        [14] = &&PLAYER(label_att_knights_rooks),
        [15] = &&PLAYER(label_att_bishops_rooks),
        [16] = &&PLAYER(label_att_rooks_rooks),
        [17] = &&PLAYER(label_att_queens_rooks),
        [18] = &&PLAYER(label_att_kings_rooks),
        [19] = &&PLAYER(label_att_pawns_bishops),
        [20] = &&PLAYER(label_att_knights_bishops),
        [21] = &&PLAYER(label_att_bishops_bishops),
        [22] = &&PLAYER(label_att_rooks_bishops),
        [23] = &&PLAYER(label_att_queens_bishops),
        [24] = &&PLAYER(label_att_kings_bishops),
        [25] = &&PLAYER(label_att_pawns_knights),
        [26] = &&PLAYER(label_att_knights_knights),
        [27] = &&PLAYER(label_att_bishops_knights),
        [28] = &&PLAYER(label_att_rooks_knights),
        [29] = &&PLAYER(label_att_queens_knights),
        [30] = &&PLAYER(label_att_kings_knights),
        [31] = &&PLAYER(label_att_pawns_pawns),
        [32] = &&PLAYER(label_att_passing),
        [33] = &&PLAYER(label_att_knights_pawns),
        [34] = &&PLAYER(label_att_bishops_pawns),
        [35] = &&PLAYER(label_att_rooks_pawns),
        [36] = &&PLAYER(label_att_queens_pawns),
        [37] = &&PLAYER(label_att_kings_pawns),
        [38] = &&PLAYER(label_mov_short_castle),
        [39] = &&PLAYER(label_mov_long_castle),
        [40] = &&PLAYER(label_promote_pawns_hostile),

        /* Tier 1: Safe Quiet Moves (Defended=1, Threatened=0) */
        [41] = &&PLAYER(label_mov_pawns_safe),
        [42] = &&PLAYER(label_mov_knights_safe),
        [43] = &&PLAYER(label_mov_bishops_safe),
        [44] = &&PLAYER(label_mov_rooks_safe),
        [45] = &&PLAYER(label_mov_queens_safe),
        [46] = &&PLAYER(label_mov_kings_safe),

        /* Tier 2: Neutral Quiet Moves (Defended=0, Threatened=0) */
        [47] = &&PLAYER(label_mov_pawns_neutral),
        [48] = &&PLAYER(label_mov_knights_neutral),
        [49] = &&PLAYER(label_mov_bishops_neutral),
        [50] = &&PLAYER(label_mov_rooks_neutral),
        [51] = &&PLAYER(label_mov_queens_neutral),
        [52] = &&PLAYER(label_mov_kings_neutral),

        /* Tier 3: Contested Quiet Moves (Defended=1, Threatened=1) */
        [53] = &&PLAYER(label_mov_pawns_contested),
        [54] = &&PLAYER(label_mov_knights_contested),
        [55] = &&PLAYER(label_mov_bishops_contested),
        [56] = &&PLAYER(label_mov_rooks_contested),
        [57] = &&PLAYER(label_mov_queens_contested),

        /* Tier 4: Hostile Quiet Moves (Defended=0, Threatened=1) */
        [58] = &&PLAYER(label_mov_pawns_hostile),
        [59] = &&PLAYER(label_mov_knights_hostile),
        [60] = &&PLAYER(label_mov_bishops_hostile),
        [61] = &&PLAYER(label_mov_rooks_hostile),
        [62] = &&PLAYER(label_mov_queens_hostile),
    };

    while (1) {
        if (picker->tos != 0ULL) {
            uint32_t to_sq = octopssp_tzcnt_u64(picker->tos);
            picker->tos = octopssp_blsr_u64(picker->tos);
            uint16_t move = PACK_MOVE(picker->current_from_sq, to_sq, picker->current_flags);
            if (move == picker->tt_move) continue;
            return move;
        }

        if (picker->froms != 0ULL) {
            uint32_t gen_index = octopssp_tzcnt_u64(picker->generator_bitfield);
            goto *gen_labels[gen_index];
        }

        if (picker->generator_bitfield != 0ULL) {
            picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
        }

        if (picker->generator_bitfield == 0ULL) {
            break;
        }

        uint32_t gen_index = octopssp_tzcnt_u64(picker->generator_bitfield);
        goto *gen_labels[gen_index];

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_black_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_QUEEN;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_black_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_ROOK;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_black_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_BISHOP;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_black_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_KNIGHT;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_QUEEN;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_ROOK;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_contested):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_BISHOP;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_queens):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_knights):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_passing):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_EN_PASSANT;
            picker->tos = st->en_passant_sq != SQ_NONE ? (PLAYER(pawn_attacks)[picker->current_from_sq] & (1ULL << st->en_passant_sq)) : 0ULL;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_short_castle):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_CASTLE_SHORT;
            picker->tos = (st->castling_rights & PLAYER_CASTLE_SHORT_RIGHT) && !(brd->all_pieces & PLAYER_SHORT_CASTLE_PATH) ? (1ULL << PLAYER_SHORT_CASTLE_SQ) : 0ULL;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_long_castle):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_CASTLE_LONG;
            picker->tos = (st->castling_rights & PLAYER_CASTLE_LONG_RIGHT) && !(brd->all_pieces & PLAYER_LONG_CASTLE_PATH) ? (1ULL << PLAYER_LONG_CASTLE_SQ) : 0ULL;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_hostile):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_KNIGHT;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
            continue;

        /* TIER 1: SAFE QUIET MOVES (Defended=1, Threatened=0) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_pawns_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t p1 = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
                bitboard_t p2 = (p1 && ((1ULL << picker->current_from_sq) & PLAYER_PAWN_START_RANK)) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
                bitboard_t targets = p1 | p2;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = unthreatened & brd->PLAYER(all_attacks);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(knight_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = knight_attacks[picker->current_from_sq] & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = unthreatened & other_def;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_bishops_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(bishop_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = bishop_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = unthreatened & other_def;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_rooks_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(rook_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = rook_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = unthreatened & other_def;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_queens_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(queen_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = queen_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = unthreatened & other_def;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_kings_safe):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(king_other_friendly_attacks)(brd);
                bitboard_t targets = king_attacks[picker->current_from_sq] & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = unthreatened & other_def;
            }
            continue;

        /* TIER 2: NEUTRAL QUIET MOVES (Defended=0, Threatened=0) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_pawns_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                   picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t p1 = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
                bitboard_t p2 = (p1 && ((1ULL << picker->current_from_sq) & PLAYER_PAWN_START_RANK)) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
                bitboard_t targets = p1 | p2;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = octopssp_andn_u64(brd->PLAYER(all_attacks), unthreatened);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(knight_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = knight_attacks[picker->current_from_sq] & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = octopssp_andn_u64(other_def, unthreatened);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_bishops_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(bishop_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = bishop_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = octopssp_andn_u64(other_def, unthreatened);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_rooks_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(rook_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = rook_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = octopssp_andn_u64(other_def, unthreatened);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_queens_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(queen_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = queen_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = octopssp_andn_u64(other_def, unthreatened);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_kings_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(king_other_friendly_attacks)(brd);
                bitboard_t targets = king_attacks[picker->current_from_sq] & ~brd->all_pieces;
                bitboard_t unthreatened = octopssp_andn_u64(brd->OPPONENT(all_attacks), targets);
                picker->tos = octopssp_andn_u64(other_def, unthreatened);
            }
            continue;

        /* TIER 3: CONTESTED QUIET MOVES (Defended=1, Threatened=1) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_pawns_contested):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t p1 = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
                bitboard_t p2 = (p1 && ((1ULL << picker->current_from_sq) & PLAYER_PAWN_START_RANK)) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
                bitboard_t targets = p1 | p2;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = threatened & brd->PLAYER(all_attacks);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_contested):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(knight_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = knight_attacks[picker->current_from_sq] & ~brd->all_pieces;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = threatened & other_def;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_bishops_contested):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(bishop_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = bishop_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = threatened & other_def;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_rooks_contested):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(rook_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = rook_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = threatened & other_def;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_queens_contested):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(queen_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = queen_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = threatened & other_def;
            }
            continue;

        /* TIER 4: HOSTILE QUIET MOVES (Defended=0, Threatened=1) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_pawns_hostile):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t p1 = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
                bitboard_t p2 = (p1 && ((1ULL << picker->current_from_sq) & PLAYER_PAWN_START_RANK)) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
                bitboard_t targets = p1 | p2;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = octopssp_andn_u64(brd->PLAYER(all_attacks), threatened);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_hostile):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(knight_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = knight_attacks[picker->current_from_sq] & ~brd->all_pieces;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = octopssp_andn_u64(other_def, threatened);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_bishops_hostile):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(bishop_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = bishop_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = octopssp_andn_u64(other_def, threatened);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_rooks_hostile):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(rook_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = rook_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = octopssp_andn_u64(other_def, threatened);
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_queens_hostile):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t other_def = PLAYER(queen_other_friendly_attacks)(brd, (square_t)picker->current_from_sq);
                bitboard_t targets = queen_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
                bitboard_t threatened = targets & brd->OPPONENT(all_attacks);
                picker->tos = octopssp_andn_u64(other_def, threatened);
            }
            continue;

#pragma GCC diagnostic pop

    }

    return MOVE_NONE;
}

