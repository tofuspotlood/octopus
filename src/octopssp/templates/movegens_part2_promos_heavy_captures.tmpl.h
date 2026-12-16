/* ========================================================================= */
/* src/octopssp/templates/movegens_part2_promos_heavy_captures.tmpl.h      */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) | Target: AMD Zen 5 (znver5)                    */
/*                                                                           */
/* Part 2 of 4: Stage 2 Tactical Sub-Generators (Indices 0..24)             */
/* Reference Contract: movegens_blueprint.md (Sections 2, 3, 4, 5)           */
/* Coverage: Pawn Promotions (0..6), Heavy MVV-LVA Captures (7..24)          */
/* In-Scope State: picker (move_picker_t*), brd (board_t*), st (state_t*)   */
/* Macro DSL Contract: Pure CONCAT(name, PLAYER_COLOR) via macro_utils.h     */
/* ========================================================================= */

PLAYER(label_promote_pawns_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_QUEEN;
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t push = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t captures = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
                picker->tos = push | captures;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_ROOK;
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t push = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t captures = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
                picker->tos = push | captures;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_BISHOP;
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t push = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t captures = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
                picker->tos = push | captures;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_knights):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_PROMOTION_KNIGHT;
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t push = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t captures = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
                picker->tos = push | captures;
            }
            continue;

        PLAYER(label_promote_pawns_safe):
            continue;
        PLAYER(label_promote_pawns_neutral):
            continue;
        PLAYER(label_promote_pawns_open):
            continue;

        /* MVV-LVA Captures against Queens (Indices 7..12) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_queens):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        /* MVV-LVA Captures against Rooks (Indices 13..18) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_rooks):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        /* MVV-LVA Captures against Bishops (Indices 19..24) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_bishops):
            if (picker->froms == 0ULL) {
                picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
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
                if (picker->froms == 0ULL) continue;
            }
            picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
            picker->froms = octopssp_blsr_u64(picker->froms);
            picker->current_flags = FLAG_NORMAL;
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;

        /* MVV-LVA Captures against Knights (Indices 25..30) */
        __asm__ volatile (".p2align 6");
        