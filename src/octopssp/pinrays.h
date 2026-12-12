/* =========================================================================
 * src/octopssp/pinrays.h - Perspective-Split Macro DSL Template
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 *
 * Included twice by bitboards.c:
 *   1. PLAYER_COLOR=white, OPPONENT_COLOR=black
 *   2. PLAYER_COLOR=black, OPPONENT_COLOR=white
 * ========================================================================= */

void PLAYER(octopssp_init_pin_rays)(board_t* brd) {
    brd->pinned_pieces = 0ULL;

    square_t king_sq = (square_t)octopssp_tzcnt_u64(brd->PLAYER(king));
    bitboard_t enemy_sliders = brd->OPPONENT(rooks) | brd->OPPONENT(bishops) | brd->OPPONENT(queens);
    bitboard_t pinner_candidates = GET_QUEEN_ATTACKS(king_sq, brd) & enemy_sliders;

    while (pinner_candidates != 0ULL) {
        square_t pinner_sq = (square_t)octopssp_tzcnt_u64(pinner_candidates);
        pinner_candidates = octopssp_blsr_u64(pinner_candidates);

        bitboard_t ray = ray_between[king_sq][pinner_sq];
        bitboard_t in_between = ray & brd->all_pieces;

        if (octopssp_popcnt64(in_between) == 1) {
            brd->pinned_pieces |= in_between;
            square_t pinned_sq = (square_t)octopssp_tzcnt_u64(in_between);
            brd->pin_ray[pinned_sq] = ray | (1ULL << pinner_sq);
        }
    }
}
