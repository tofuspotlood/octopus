/* ========================================================================= */
/* src/octopssp/templates/movegens_part4_quiets.tmpl.h                       */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) | Target: AMD Zen 5 (znver5)                    */
/*                                                                           */
/* Part 4 of 4 (v2 Fixed): Stage 3 Quiet Sub-Generators (Indices 41..62)               */
/* Reference Contract: movegens_blueprint.md (Sections 2, 3, 4, 5)           */
/* Coverage: Quiet Pawn Pushes (41..43), Quiet Piece Steps (44..62)         */
/* In-Scope State: picker (move_picker_t*), brd (board_t*), st (state_info_t*)*/
/* Macro DSL Contract: Pure CONCAT(name, PLAYER_COLOR) via macro_utils.h     */
/* ========================================================================= */

        /* ===================================================================== */
        /* STAGE 3 QUIET SUB-GENERATOR LABELS (Indices 41..62)                  */
        /* ===================================================================== */

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_pawns_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) {
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t p1 = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t p1_safe = octopssp_andn_u64(brd->OPPONENT(all_attacks), p1) & brd->PLAYER(all_attacks);
                bitboard_t p2 = (p1 != 0ULL && (from_bb & PLAYER_PAWN_START_RANK)) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
                bitboard_t p2_safe = octopssp_andn_u64(brd->OPPONENT(all_attacks), p2) & brd->PLAYER(all_attacks);
                picker->tos = p1_safe | p2_safe;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_safe):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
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
                picker->froms = brd->PLAYER(king);
                if (picker->froms == 0ULL) {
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
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t p1 = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t p2 = (p1 != 0ULL && (from_bb & PLAYER_PAWN_START_RANK)) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
                bitboard_t p1_neutral = octopssp_andn_u64(brd->OPPONENT(all_attacks) | brd->PLAYER(all_attacks), p1);
                bitboard_t p2_neutral = octopssp_andn_u64(brd->OPPONENT(all_attacks) | brd->PLAYER(all_attacks), p2);
                picker->tos = p1_neutral | p2_neutral;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_knights_neutral):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) {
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
                picker->froms = brd->PLAYER(king);
                if (picker->froms == 0ULL) {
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
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t p1 = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t p2 = (p1 != 0ULL && (from_bb & PLAYER_PAWN_START_RANK)) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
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
                    continue;
                }
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t p1 = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t p2 = (p1 != 0ULL && (from_bb & PLAYER_PAWN_START_RANK)) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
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
    }

    return MOVE_NONE;
}
#pragma GCC diagnostic pop
