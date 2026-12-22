/* ========================================================================= */
/* src/octopssp/moves.c - Layer 4B: Board State Mutations & Reversals Impl  */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include <stdint.h>
#include <stdbool.h>

#if __has_include("types.h")
#include "types.h"
#elif __has_include("octopssp/include/types.h")
#include "octopssp/include/types.h"
#else
#include "../src/octopssp/include/types.h"
#endif

#if __has_include("state_info.h")
#include "state_info.h"
#elif __has_include("octopssp/include/state_info.h")
#include "octopssp/include/state_info.h"
#else
#include "../src/octopssp/include/state_info.h"
#endif

#if __has_include("bitboards.h")
#include "bitboards.h"
#elif __has_include("octopssp/include/bitboards.h")
#include "octopssp/include/bitboards.h"
#else
#include "../src/octopssp/include/bitboards.h"
#endif

#if __has_include("moves.h")
#include "moves.h"
#elif __has_include("octopssp/include/moves.h")
#include "octopssp/include/moves.h"
#else
#include "../src/octopssp/include/moves.h"
#endif

#if __has_include("macro_utils.h")
#include "macro_utils.h"
#elif __has_include("octopssp/macro_utils.h")
#include "octopssp/macro_utils.h"
#else
#include "../src/octopssp/macro_utils.h"
#endif

/* -------------------------------------------------------------------------
 * White Specialization (make_move, unmake_move, leaves_king_in_check)
 * ------------------------------------------------------------------------- */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black

#if __has_include("makemove_tmpl.h")
#include "makemove_tmpl.h"
#elif __has_include("octopssp/templates/makemove_tmpl.h")
#include "octopssp/templates/makemove_tmpl.h"
#elif __has_include("templates/makemove_tmpl.h")
#include "templates/makemove_tmpl.h"
#else
#include "../templates/makemove_tmpl.h"
#endif

#if __has_include("unmakemove_tmpl.h")
#include "unmakemove_tmpl.h"
#elif __has_include("octopssp/templates/unmakemove_tmpl.h")
#include "octopssp/templates/unmakemove_tmpl.h"
#elif __has_include("templates/unmakemove_tmpl.h")
#include "templates/unmakemove_tmpl.h"
#else
#include "../templates/unmakemove_tmpl.h"
#endif

bool PLAYER(octopssp_leaves_king_in_check)(const board_t* brd, uint16_t move, const state_info_t* st) {
    if (!brd || move == MOVE_NONE) return false;

    square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
    square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
    uint8_t  flags   = UNPACK_MOVE_FLAGS(move);

    bitboard_t from_bb = (1ULL << from_sq);
    bitboard_t king_bb = brd->PLAYER(king);
    square_t   king_sq = king_bb ? (square_t)octopssp_tzcnt_u64(king_bb) : SQ_NONE;

    /* Active pin state: strictly use st frame when available, falling back to board_t only when st is NULL */
    bitboard_t active_pinned = st ? st->pinned_pieces : brd->pinned_pieces;
    bitboard_t active_pin_ray = st ? st->pin_ray[from_sq] : brd->pin_ray[from_sq];

    /* Fast Path (~90% of moves): Unpinned piece, not in check, not en passant, not king move */
    if (from_sq != king_sq && (!st || !st->checkers) && flags != FLAG_EN_PASSANT) {
        if (!(from_bb & active_pinned)) {
            return false;
        }
        /* Pinned piece check: must step along king-to-pinner ray mask */
        return ((1ULL << to_sq) & active_pin_ray) == 0ULL;
    }

    /* King Move / Check / En-Passant Evaluation */
    square_t current_king_sq = (from_sq == king_sq) ? to_sq : king_sq;

    bitboard_t spec_all = (brd->all_pieces ^ from_bb) | (1ULL << to_sq);
    bitboard_t spec_opp_all = brd->OPPONENT(all_pieces) & ~(1ULL << to_sq);

    if (flags == FLAG_EN_PASSANT) {
        square_t ep_cap = PLAYER(EP_CAP_SQ)(to_sq);
        spec_all &= ~(1ULL << ep_cap);
        spec_opp_all &= ~(1ULL << ep_cap);
    }

    /* Check for opponent pawn attacks against current_king_sq */
    bitboard_t opp_pawns = brd->OPPONENT(pawns) & spec_opp_all;
    if (PLAYER(pawn_attacks)[current_king_sq] & opp_pawns) return true;

    /* Check for opponent knight attacks */
    bitboard_t opp_knights = brd->OPPONENT(knights) & spec_opp_all;
    if (knight_attacks[current_king_sq] & opp_knights) return true;

    /* Check for opponent king attacks */
    bitboard_t opp_king = brd->OPPONENT(king) & spec_opp_all;
    if (king_attacks[current_king_sq] & opp_king) return true;

    bitboard_t to_bb = (1ULL << to_sq);
    bool is_capture = (to_bb & brd->OPPONENT(all_pieces)) != 0ULL;

    /* Check for opponent slider attacks (Bishops, Rooks, Queens) */
    bitboard_t opp_bishops_queens = (brd->OPPONENT(bishops) | brd->OPPONENT(queens)) & spec_opp_all;
    if (opp_bishops_queens) {
        board_t temp_brd = *brd;
        temp_brd.all_pieces = spec_all;
        if (flags == FLAG_EN_PASSANT) {
            square_t ep_cap = PLAYER(EP_CAP_SQ)(to_sq);
            temp_brd.a1h8_pieces ^= a1h8_lomask[from_sq] ^ a1h8_lomask[to_sq] ^ a1h8_lomask[ep_cap];
            temp_brd.a8h1_pieces ^= a8h1_lomask[from_sq] ^ a8h1_lomask[to_sq] ^ a8h1_lomask[ep_cap];
        } else if (is_capture) {
            temp_brd.a1h8_pieces ^= a1h8_lomask[from_sq];
            temp_brd.a8h1_pieces ^= a8h1_lomask[from_sq];
        } else {
            temp_brd.a1h8_pieces ^= a1h8_lomask[from_sq] ^ a1h8_lomask[to_sq];
            temp_brd.a8h1_pieces ^= a8h1_lomask[from_sq] ^ a8h1_lomask[to_sq];
        }
        if (bishop_attacks(current_king_sq, &temp_brd) & opp_bishops_queens) return true;
    }

    bitboard_t opp_rooks_queens = (brd->OPPONENT(rooks) | brd->OPPONENT(queens)) & spec_opp_all;
    if (opp_rooks_queens) {
        board_t temp_brd = *brd;
        temp_brd.all_pieces = spec_all;
        if (flags == FLAG_EN_PASSANT) {
            square_t ep_cap = PLAYER(EP_CAP_SQ)(to_sq);
            temp_brd.file_pieces ^= file_lomask[from_sq] ^ file_lomask[to_sq] ^ file_lomask[ep_cap];
        } else if (is_capture) {
            temp_brd.file_pieces ^= file_lomask[from_sq];
        } else {
            temp_brd.file_pieces ^= file_lomask[from_sq] ^ file_lomask[to_sq];
        }
        if (rook_attacks(current_king_sq, &temp_brd) & opp_rooks_queens) return true;
    }

    return false;
}

#undef PLAYER_COLOR
#undef OPPONENT_COLOR

/* -------------------------------------------------------------------------
 * Black Specialization (make_move, unmake_move, leaves_king_in_check)
 * ------------------------------------------------------------------------- */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white

#if __has_include("makemove_tmpl.h")
#include "makemove_tmpl.h"
#elif __has_include("octopssp/templates/makemove_tmpl.h")
#include "octopssp/templates/makemove_tmpl.h"
#elif __has_include("templates/makemove_tmpl.h")
#include "templates/makemove_tmpl.h"
#else
#include "../templates/makemove_tmpl.h"
#endif

#if __has_include("unmakemove_tmpl.h")
#include "unmakemove_tmpl.h"
#elif __has_include("octopssp/templates/unmakemove_tmpl.h")
#include "octopssp/templates/unmakemove_tmpl.h"
#elif __has_include("templates/unmakemove_tmpl.h")
#include "templates/unmakemove_tmpl.h"
#else
#include "../templates/unmakemove_tmpl.h"
#endif

bool PLAYER(octopssp_leaves_king_in_check)(const board_t* brd, uint16_t move, const state_info_t* st) {
    if (!brd || move == MOVE_NONE) return false;

    square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
    square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
    uint8_t  flags   = UNPACK_MOVE_FLAGS(move);

    bitboard_t from_bb = (1ULL << from_sq);
    bitboard_t king_bb = brd->PLAYER(king);
    square_t   king_sq = king_bb ? (square_t)octopssp_tzcnt_u64(king_bb) : SQ_NONE;

    /* Active pin state: strictly use st frame when available, falling back to board_t only when st is NULL */
    bitboard_t active_pinned = st ? st->pinned_pieces : brd->pinned_pieces;
    bitboard_t active_pin_ray = st ? st->pin_ray[from_sq] : brd->pin_ray[from_sq];

    /* Fast Path (~90% of moves): Unpinned piece, not in check, not en passant, not king move */
    if (from_sq != king_sq && (!st || !st->checkers) && flags != FLAG_EN_PASSANT) {
        if (!(from_bb & active_pinned)) {
            return false;
        }
        /* Pinned piece check: must step along king-to-pinner ray mask */
        return ((1ULL << to_sq) & active_pin_ray) == 0ULL;
    }

    /* King Move / Check / En-Passant Evaluation */
    square_t current_king_sq = (from_sq == king_sq) ? to_sq : king_sq;

    bitboard_t spec_all = (brd->all_pieces ^ from_bb) | (1ULL << to_sq);
    bitboard_t spec_opp_all = brd->OPPONENT(all_pieces) & ~(1ULL << to_sq);

    if (flags == FLAG_EN_PASSANT) {
        square_t ep_cap = PLAYER(EP_CAP_SQ)(to_sq);
        spec_all &= ~(1ULL << ep_cap);
        spec_opp_all &= ~(1ULL << ep_cap);
    }

    /* Check for opponent pawn attacks against current_king_sq */
    bitboard_t opp_pawns = brd->OPPONENT(pawns) & spec_opp_all;
    if (PLAYER(pawn_attacks)[current_king_sq] & opp_pawns) return true;

    /* Check for opponent knight attacks */
    bitboard_t opp_knights = brd->OPPONENT(knights) & spec_opp_all;
    if (knight_attacks[current_king_sq] & opp_knights) return true;

    /* Check for opponent king attacks */
    bitboard_t opp_king = brd->OPPONENT(king) & spec_opp_all;
    if (king_attacks[current_king_sq] & opp_king) return true;

    bitboard_t to_bb = (1ULL << to_sq);
    bool is_capture = (to_bb & brd->OPPONENT(all_pieces)) != 0ULL;

    /* Check for opponent slider attacks (Bishops, Rooks, Queens) */
    bitboard_t opp_bishops_queens = (brd->OPPONENT(bishops) | brd->OPPONENT(queens)) & spec_opp_all;
    if (opp_bishops_queens) {
        board_t temp_brd = *brd;
        temp_brd.all_pieces = spec_all;
        if (flags == FLAG_EN_PASSANT) {
            square_t ep_cap = PLAYER(EP_CAP_SQ)(to_sq);
            temp_brd.a1h8_pieces ^= a1h8_lomask[from_sq] ^ a1h8_lomask[to_sq] ^ a1h8_lomask[ep_cap];
            temp_brd.a8h1_pieces ^= a8h1_lomask[from_sq] ^ a8h1_lomask[to_sq] ^ a8h1_lomask[ep_cap];
        } else if (is_capture) {
            temp_brd.a1h8_pieces ^= a1h8_lomask[from_sq];
            temp_brd.a8h1_pieces ^= a8h1_lomask[from_sq];
        } else {
            temp_brd.a1h8_pieces ^= a1h8_lomask[from_sq] ^ a1h8_lomask[to_sq];
            temp_brd.a8h1_pieces ^= a8h1_lomask[from_sq] ^ a8h1_lomask[to_sq];
        }
        if (bishop_attacks(current_king_sq, &temp_brd) & opp_bishops_queens) return true;
    }

    bitboard_t opp_rooks_queens = (brd->OPPONENT(rooks) | brd->OPPONENT(queens)) & spec_opp_all;
    if (opp_rooks_queens) {
        board_t temp_brd = *brd;
        temp_brd.all_pieces = spec_all;
        if (flags == FLAG_EN_PASSANT) {
            square_t ep_cap = PLAYER(EP_CAP_SQ)(to_sq);
            temp_brd.file_pieces ^= file_lomask[from_sq] ^ file_lomask[to_sq] ^ file_lomask[ep_cap];
        } else if (is_capture) {
            temp_brd.file_pieces ^= file_lomask[from_sq];
        } else {
            temp_brd.file_pieces ^= file_lomask[from_sq] ^ file_lomask[to_sq];
        }
        if (rook_attacks(current_king_sq, &temp_brd) & opp_rooks_queens) return true;
    }

    return false;
}

#undef PLAYER_COLOR
#undef OPPONENT_COLOR
