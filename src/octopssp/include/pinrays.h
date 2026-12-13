/* =========================================================================
 * src/octopssp/bitboards_impl.h - Perspective-Split Macro DSL Template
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

    /* 1. Orthogonal Pinners (Rooks & Queens) */
    bitboard_t orth_pinners = brd->OPPONENT(rooks) | brd->OPPONENT(queens);
    while (orth_pinners != 0ULL) {
        square_t pinner_sq = (square_t)octopssp_tzcnt_u64(orth_pinners);
        orth_pinners = octopssp_blsr_u64(orth_pinners);

        bitboard_t ray = ray_between[king_sq][pinner_sq];
        if (ray != 0ULL && (king_sq / 8 == pinner_sq / 8 || king_sq % 8 == pinner_sq % 8)) {
            bitboard_t in_between = ray & brd->all_pieces;
            if (octopssp_popcnt_u64(in_between) == 1) {
                brd->pinned_pieces |= in_between;
                square_t pinned_sq = (square_t)octopssp_tzcnt_u64(in_between);
                brd->pin_ray[pinned_sq] = ray | (1ULL << pinner_sq);
            }
        }
    }

    /* 2. Diagonal Pinners (Bishops & Queens) */
    bitboard_t diag_pinners = brd->OPPONENT(bishops) | brd->OPPONENT(queens);
    while (diag_pinners != 0ULL) {
        square_t pinner_sq = (square_t)octopssp_tzcnt_u64(diag_pinners);
        diag_pinners = octopssp_blsr_u64(diag_pinners);

        bitboard_t ray = ray_between[king_sq][pinner_sq];
        int r_diff = (int)(king_sq / 8) - (int)(pinner_sq / 8);
        int f_diff = (int)(king_sq % 8) - (int)(pinner_sq % 8);

        if (ray != 0ULL && abs(r_diff) == abs(f_diff)) {
            bitboard_t in_between = ray & brd->all_pieces;
            if (octopssp_popcnt_u64(in_between) == 1) {
                brd->pinned_pieces |= in_between;
                square_t pinned_sq = (square_t)octopssp_tzcnt_u64(in_between);
                brd->pin_ray[pinned_sq] = ray | (1ULL << pinner_sq);
            }
        }
    }
}

