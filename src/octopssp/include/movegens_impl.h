/* ========================================================================= */
/* src/octopssp/include/movegens_impl.h - Color-Specialized Micro-Generators */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                     */
/* Standard: C11 (-std=c11)                                                 */
/* ========================================================================= */

uint16_t PLAYER(octopssp_get_next_move)(move_picker_t* picker, const board_t* brd, state_info_t* st) {
    if (!picker || !brd) return MOVE_NONE;
    (void)st;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"

    /* 63-Element Labeled Computed GOTO Jump Table */
    static const void* gen_labels[NUM_GENERATORS] = {
        [ 0] = &&PLAYER(label_promote_pawns_black_queens),
        [ 1] = &&PLAYER(label_promote_pawns_black_rooks),
        [ 2] = &&PLAYER(label_promote_pawns_black_bishops),
        [ 3] = &&PLAYER(label_promote_pawns_black_knights),
        [ 4] = &&PLAYER(label_promote_pawns_safe),
        [ 5] = &&PLAYER(label_promote_pawns_neutral),
        [ 6] = &&PLAYER(label_promote_pawns_open),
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
        [40] = &&PLAYER(label_promote_pawns_sacrifice),
        [41] = &&PLAYER(label_mov_pawns_safe),
        [42] = &&PLAYER(label_mov_pawns_neutral),
        [43] = &&PLAYER(label_mov_pawns_open),
        [44] = &&PLAYER(label_mov_knights_safe),
        [45] = &&PLAYER(label_mov_knights_neutral),
        [46] = &&PLAYER(label_mov_knights_open),
        [47] = &&PLAYER(label_mov_bishops_safe),
        [48] = &&PLAYER(label_mov_bishops_neutral),
        [49] = &&PLAYER(label_mov_bishops_open),
        [50] = &&PLAYER(label_mov_rooks_safe),
        [51] = &&PLAYER(label_mov_rooks_neutral),
        [52] = &&PLAYER(label_mov_rooks_open),
        [53] = &&PLAYER(label_mov_queens_safe),
        [54] = &&PLAYER(label_mov_queens_neutral),
        [55] = &&PLAYER(label_mov_queens_open),
        [56] = &&PLAYER(label_mov_kings_safe),
        [57] = &&PLAYER(label_mov_kings_neutral),
        [58] = &&PLAYER(label_mov_pawns_sacrifice),
        [59] = &&PLAYER(label_mov_knights_sacrifice),
        [60] = &&PLAYER(label_mov_bishops_sacrifice),
        [61] = &&PLAYER(label_mov_rooks_sacrifice),
        [62] = &&PLAYER(label_mov_queens_sacrifice),
    };

    while (1) {
        if (picker->tos != 0ULL) {
            uint32_t to_sq = (uint32_t)_tzcnt_u64(picker->tos);
            picker->tos = _blsr_u64(picker->tos);
            uint16_t move = PACK_MOVE(picker->current_from_sq, to_sq, picker->current_flags);
            if (move == picker->tt_move) continue;
            return move;
        }

        if (picker->froms != 0ULL) {
            uint32_t gen_index = (uint32_t)_tzcnt_u64(picker->generator_bitfield);
            goto *gen_labels[gen_index];
        }

        if (picker->generator_bitfield != 0ULL) {
            picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
        }

        if (picker->generator_bitfield == 0ULL) {
            break;
        }

        uint32_t gen_index = (uint32_t)_tzcnt_u64(picker->generator_bitfield);
        goto *gen_labels[gen_index];

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_black_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_QUEEN;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_black_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_ROOK;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_black_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_BISHOP;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_black_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_KNIGHT;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_QUEEN;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_ROOK;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_open):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_BISHOP;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_queens):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_knights):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(knights);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_passing):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_EN_PASSANT;
            picker->tos = st->en_passant_sq != SQ_NONE ? (PLAYER(pawn_attacks)[picker->current_from_sq] & (1ULL << st->en_passant_sq)) : 0ULL;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_short_castle):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_CASTLE_SHORT;
            picker->tos = (st->castling_rights & PLAYER_CASTLE_SHORT_RIGHT) && !(brd->all_pieces & PLAYER_SHORT_CASTLE_PATH) ? (1ULL << PLAYER_SHORT_CASTLE_SQ) : 0ULL;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_long_castle):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_CASTLE_LONG;
            picker->tos = (st->castling_rights & PLAYER_CASTLE_LONG_RIGHT) && !(brd->all_pieces & PLAYER_LONG_CASTLE_PATH) ? (1ULL << PLAYER_LONG_CASTLE_SQ) : 0ULL;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_sacrifice):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_KNIGHT;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_pawns_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_pawns_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PAWN_START_RANK;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = (PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces) ? (PAWN_PUSH(PAWN_PUSH(1ULL << picker->current_from_sq)) & ~brd->all_pieces) : 0ULL;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_pawns_open):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_open):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_bishops_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_bishops_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_bishops_open):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_rooks_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_rooks_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_rooks_open):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_queens_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_queens_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_queens_open):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_kings_safe):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_kings_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = 1ULL << PLAYER_KING_SQ;
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_pawns_sacrifice):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PAWN_PUSH(1ULL << picker->current_from_sq) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_sacrifice):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = knight_attacks[picker->current_from_sq] & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_bishops_sacrifice):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(bishops);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_rooks_sacrifice):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(rooks);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = rook_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_queens_sacrifice):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(queens);
                if (picker->froms == 0ULL) {
                    picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
                    continue;
                }
            }
            picker->current_from_sq = (uint32_t)_tzcnt_u64(picker->froms);
            picker->froms = _blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = queen_attacks(picker->current_from_sq, brd) & ~brd->all_pieces;
            continue;

#pragma GCC diagnostic pop

    }

    return MOVE_NONE;
}

