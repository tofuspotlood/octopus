/* ========================================================================= */
/* src/octopssp/templates/movegens_part2_promos_heavy_captures_tmpl.h      */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) | Target: AMD Zen 5 (znver5)                    */
/*                                                                           */
/* Part 2 of 4 (v3 Refactored): Stage 2 Tactical Sub-Generators (Indices 0..21)     */
/* Reference Contract: movegens_blueprint.md (Sections 2, 3, 4, 5)           */
/* Coverage: Pawn Promotions (0..3), Heavy MVV-LVA Captures (4..21)          */
/* In-Scope State: picker (move_picker_t*), brd (board_t*), st (state_info_t*)*/
/* Macro DSL Contract: Pure CONCAT(name, PLAYER_COLOR) via macro_utils.h     */
/* ========================================================================= */

        /* ===================================================================== */
        /* STAGE 2 TACTICAL SUB-GENERATOR LABELS (Indices 0..21)                 */
        /* ===================================================================== */

        /* Pawn Promotions (Indices 0..3) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_queens):
            SET_FROMS_MASK(pawns, PLAYER_PROMOTION_RANK, FLAG_PROMOTION_QUEEN);
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t push = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t captures = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
                picker->tos = push | captures;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_rooks):
            SET_FROMS_MASK(pawns, PLAYER_PROMOTION_RANK, FLAG_PROMOTION_ROOK);
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t push = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t captures = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
                picker->tos = push | captures;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_bishops):
            SET_FROMS_MASK(pawns, PLAYER_PROMOTION_RANK, FLAG_PROMOTION_BISHOP);
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t push = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t captures = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
                picker->tos = push | captures;
            }
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_promote_pawns_knights):
            SET_FROMS_MASK(pawns, PLAYER_PROMOTION_RANK, FLAG_PROMOTION_KNIGHT);
            {
                bitboard_t from_bb = (1ULL << picker->current_from_sq);
                bitboard_t push = PAWN_PUSH(from_bb) & ~brd->all_pieces;
                bitboard_t captures = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(all_pieces);
                picker->tos = push | captures;
            }
            continue;

        /* MVV-LVA Captures against Queens (Indices 4..9) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_queens):
            SET_FROMS_MASK(pawns, ~PLAYER_PROMOTION_RANK, FLAG_NORMAL);
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_queens):
            SET_FROMS(knights);
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_queens):
            SET_FROMS(bishops);
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_queens):
            SET_FROMS(rooks);
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_queens):
            SET_FROMS(queens);
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(queens);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_queens):
            SET_FROMS(king);
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(queens);
            continue;

        /* MVV-LVA Captures against Rooks (Indices 10..15) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_rooks):
            SET_FROMS_MASK(pawns, ~PLAYER_PROMOTION_RANK, FLAG_NORMAL);
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_rooks):
            SET_FROMS(knights);
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_rooks):
            SET_FROMS(bishops);
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_rooks):
            SET_FROMS(rooks);
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_rooks):
            SET_FROMS(queens);
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(rooks);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_rooks):
            SET_FROMS(king);
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(rooks);
            continue;

        /* MVV-LVA Captures against Bishops (Indices 16..21) */
        __asm__ volatile (".p2align 6");
        PLAYER(label_att_pawns_bishops):
            SET_FROMS_MASK(pawns, ~PLAYER_PROMOTION_RANK, FLAG_NORMAL);
            picker->tos = PLAYER(pawn_attacks)[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_knights_bishops):
            SET_FROMS(knights);
            picker->tos = knight_attacks[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_bishops_bishops):
            SET_FROMS(bishops);
            picker->tos = bishop_attacks(picker->current_from_sq, brd) & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_rooks_bishops):
            SET_FROMS(rooks);
            picker->tos = rook_attacks(picker->current_from_sq, brd) & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_queens_bishops):
            SET_FROMS(queens);
            picker->tos = queen_attacks(picker->current_from_sq, brd) & brd->OPPONENT(bishops);
            continue;

        __asm__ volatile (".p2align 6");
        PLAYER(label_att_kings_bishops):
            SET_FROMS(king);
            picker->tos = king_attacks[picker->current_from_sq] & brd->OPPONENT(bishops);
            continue;
