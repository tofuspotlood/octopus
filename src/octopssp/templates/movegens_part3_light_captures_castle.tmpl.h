/* ========================================================================= */
/* src/octopssp/templates/movegens_part3_light_captures_castle.tmpl.h       */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) | Target: AMD Zen 5 (znver5)                    */
/*                                                                           */
/* Part 3 of 4: Stage 2 Tactical Sub-Generators (Indices 25..40)            */
/* Reference Contract: movegens_blueprint.md (Sections 2, 3, 4, 5)           */
/* Coverage: Light MVV-LVA Captures (25..37), EP (32), Castling (38..39)    */
/* In-Scope State: picker (move_picker_t*), brd (board_t*), st (state_t*)   */
/* Macro DSL Contract: Pure CONCAT(name, PLAYER_COLOR) via macro_utils.h     */
/* ========================================================================= */

PLAYER(label_att_pawns_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(knights);
            continue;

        /* MVV-LVA Captures against Pawns & En Passant (Indices 31..37) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(pawns);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_passing):
            if (picker->froms == 0ULL) {
                if (st->en_passant_sq != SQ_NONE) {
                    square_t ep_sq = st->en_passant_sq;
                    bitboard_t attackers = brd->PLAYER(pawns) & OPPONENT(pawn_attacks)[ep_sq];
                    if (attackers != 0ULL) {
                        picker->froms = attackers;
                        picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
                        picker->froms = octopssp_blsr_u64(picker->froms);
                        picker->current_flags = FLAG_EN_PASSANT;
                        picker->tos = 1ULL << ep_sq;
                        continue;
                    }
                }
                continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_EN_PASSANT;
            {
                square_t ep_sq = st->en_passant_sq;
                picker->tos = 1ULL << ep_sq;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_pawns):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(knights);
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(pawns);
            continue;

        /* Castling (Indices 38..39) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_short_castle):
            if (picker->froms == 0ULL) {
                if ((st->castling_rights & PLAYER_CASTLE_SHORT_RIGHT) != 0ULL &&
                    (brd->all_pieces & PLAYER_SHORT_CASTLE_PATH) == 0ULL &&
                    (brd->OPPONENT(all_attacks) & ((1ULL << PLAYER_KING_SQ) | PLAYER_SHORT_CASTLE_PATH)) == 0ULL) {
                    picker->froms = 1ULL << PLAYER_KING_SQ;
                    picker->current_from_sq = PLAYER_KING_SQ;
                    picker->froms = 0ULL;
                    picker->current_flags = FLAG_CASTLE_SHORT;
                    picker->tos = 1ULL << PLAYER_SHORT_CASTLE_SQ;
                    continue;
                }
                continue;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_mov_long_castle):
            if (picker->froms == 0ULL) {
                if ((st->castling_rights & PLAYER_CASTLE_LONG_RIGHT) != 0ULL &&
                    (brd->all_pieces & PLAYER_LONG_CASTLE_PATH) == 0ULL &&
                    (brd->OPPONENT(all_attacks) & ((1ULL << PLAYER_KING_SQ) | (1ULL << (PLAYER_KING_SQ - 1)) | (1ULL << (PLAYER_KING_SQ - 2)))) == 0ULL) {
                    picker->froms = 1ULL << PLAYER_KING_SQ;
                    picker->current_from_sq = PLAYER_KING_SQ;
                    picker->froms = 0ULL;
                    picker->current_flags = FLAG_CASTLE_LONG;
                    picker->tos = 1ULL << PLAYER_LONG_CASTLE_SQ;
                    continue;
                }
                continue;
            }
            continue;

        PLAYER(label_promote_pawns_sacrifice):
            continue;

        /* ===================================================================== */
        /* STAGE 3 QUIET SUB-GENERATOR LABELS (Indices 41..62)                  */
        /* ===================================================================== */

        __asm__ volatile (".p2align 6");
        