/* ========================================================================= */
/* src/octopssp/include/movegens.h - Layer 4A: Move Generator Headers       */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#ifndef OCTOPSSP_MOVEGENS_H
#define OCTOPSSP_MOVEGENS_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#if __has_include("types.h")
#include "types.h"
#elif __has_include("octopssp/include/types.h")
#include "octopssp/include/types.h"
#else
#include "../types.h"
#endif

#if __has_include("state_info.h")
#include "state_info.h"
#elif __has_include("octopssp/include/state_info.h")
#include "octopssp/include/state_info.h"
#else
#include "../state_info.h"
#endif

#if __has_include("bitboards.h")
#include "bitboards.h"
#elif __has_include("octopssp/include/bitboards.h")
#include "octopssp/include/bitboards.h"
#else
#include "../bitboards.h"
#endif

#if __has_include("chess.h")
#include "chess.h"
#elif __has_include("octopssp/include/chess.h")
#include "octopssp/include/chess.h"
#else
#include "../chess.h"
#endif

#if __has_include("macro_utils.h")
#include "macro_utils.h"
#elif __has_include("octopssp/macro_utils.h")
#include "octopssp/macro_utils.h"
#else
#include "../macro_utils.h"
#endif

/* Forward declarations for perspective-split attack functions */
static inline void octopssp_update_pawn_attacks_white(board_t* brd);
static inline void octopssp_update_pawn_attacks_black(board_t* brd);
static inline void octopssp_update_knight_attacks_white(board_t* brd);
static inline void octopssp_update_knight_attacks_black(board_t* brd);
static inline void octopssp_update_king_attacks_white(board_t* brd);
static inline void octopssp_update_king_attacks_black(board_t* brd);
static inline void octopssp_update_bishop_attacks_white(board_t* brd);
static inline void octopssp_update_bishop_attacks_black(board_t* brd);
static inline void octopssp_update_rook_attacks_white(board_t* brd);
static inline void octopssp_update_rook_attacks_black(board_t* brd);
static inline void octopssp_update_queen_attacks_white(board_t* brd);
static inline void octopssp_update_queen_attacks_black(board_t* brd);
static inline void octopssp_reaggregate_all_attacks_white(board_t* brd);
static inline void octopssp_reaggregate_all_attacks_black(board_t* brd);
static inline void octopssp_update_attack_bitboards_white(board_t* brd);
static inline void octopssp_update_attack_bitboards_black(board_t* brd);
static inline void octopssp_update_attack_bitboards_incremental_white(board_t* brd, uint16_t move, const state_info_t* st);
static inline void octopssp_update_attack_bitboards_incremental_black(board_t* brd, uint16_t move, const state_info_t* st);

#define PLAYER_COLOR white
#define OPPONENT_COLOR black
#if __has_include("attack_tmpl.h")
#include "attack_tmpl.h"
#elif __has_include("octopssp/templates/attack_tmpl.h")
#include "octopssp/templates/attack_tmpl.h"
#elif __has_include("templates/attack_tmpl.h")
#include "templates/attack_tmpl.h"
#else
#include "../templates/attack_tmpl.h"
#endif
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

#define PLAYER_COLOR black
#define OPPONENT_COLOR white
#if __has_include("attack_tmpl.h")
#include "attack_tmpl.h"
#elif __has_include("octopssp/templates/attack_tmpl.h")
#include "octopssp/templates/attack_tmpl.h"
#elif __has_include("templates/attack_tmpl.h")
#include "templates/attack_tmpl.h"
#else
#include "../templates/attack_tmpl.h"
#endif
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

#define NUM_GENERATORS 64

/* Stage Bitmasks (Indices 0..37 for Stage 2, Indices 38..63 for Stage 3) */
#define STAGE2_TACTICAL_MASK 0x0000003FFFFFFFFFULL
#define STAGE3_QUIET_MASK    0xFFFFFFC000000000ULL

/* Dedicated Double Pawn Push Generator Bits (Indices 39, 46, 53, 59) */
#define GEN_MOV_PAWNS_DOUBLE_SAFE      39
#define GEN_MOV_PAWNS_DOUBLE_NEUTRAL   46
#define GEN_MOV_PAWNS_DOUBLE_CONTESTED 53
#define GEN_MOV_PAWNS_DOUBLE_HOSTILE   59

#define DOUBLE_PAWN_PUSH_MASK ( (1ULL << GEN_MOV_PAWNS_DOUBLE_SAFE)      | \
                                (1ULL << GEN_MOV_PAWNS_DOUBLE_NEUTRAL)   | \
                                (1ULL << GEN_MOV_PAWNS_DOUBLE_CONTESTED) | \
                                (1ULL << GEN_MOV_PAWNS_DOUBLE_HOSTILE) )

/* ========================================================================= */
/* STAGE 2 TACTICAL SUB-GENERATOR PRUNING MASKS (Indices 0..37)             */
/* ========================================================================= */

/* 1. Pawn Promotion Generators (Indices 0..3, 37) */
#define STAGE2_PROMOTIONS_MASK ( (1ULL << 0)  | /* Promo Queens  */ \
                                 (1ULL << 1)  | /* Promo Rooks   */ \
                                 (1ULL << 2)  | /* Promo Bishops */ \
                                 (1ULL << 3)  | /* Promo Knights */ \
                                 (1ULL << 37) ) /* Promo Sacs    */

/* 2. Castling Generators (Indices 35, 36) */
#define STAGE2_CASTLE_SHORT_MASK (1ULL << 35)
#define STAGE2_CASTLE_LONG_MASK  (1ULL << 36)
#define STAGE2_CASTLE_ALL_MASK   (STAGE2_CASTLE_SHORT_MASK | STAGE2_CASTLE_LONG_MASK)

/* 3. En Passant Generator (Index 29) */
#define STAGE2_EN_PASSANT_MASK   (1ULL << 29)

/* 4. Friendly Attacker Piece-Presence Masks (by attacker piece type) */
#define STAGE2_PAWN_ATTACKERS_MASK   ( (1ULL << 4)  | (1ULL << 10) | (1ULL << 16) | (1ULL << 22) | (1ULL << 28) | STAGE2_EN_PASSANT_MASK )
#define STAGE2_KNIGHT_ATTACKERS_MASK ( (1ULL << 5)  | (1ULL << 11) | (1ULL << 17) | (1ULL << 23) | (1ULL << 30) )
#define STAGE2_BISHOP_ATTACKERS_MASK ( (1ULL << 6)  | (1ULL << 12) | (1ULL << 18) | (1ULL << 24) | (1ULL << 31) )
#define STAGE2_ROOK_ATTACKERS_MASK   ( (1ULL << 7)  | (1ULL << 13) | (1ULL << 19) | (1ULL << 25) | (1ULL << 32) )
#define STAGE2_QUEEN_ATTACKERS_MASK  ( (1ULL << 8)  | (1ULL << 14) | (1ULL << 20) | (1ULL << 26) | (1ULL << 33) )

/* 5. Opponent Victim Piece-Presence Masks (by target victim piece type) */
#define STAGE2_QUEEN_VICTIMS_MASK  ( (1ULL << 4)  | (1ULL << 5)  | (1ULL << 6)  | (1ULL << 7)  | (1ULL << 8)  | (1ULL << 9) )
#define STAGE2_ROOK_VICTIMS_MASK   ( (1ULL << 10) | (1ULL << 11) | (1ULL << 12) | (1ULL << 13) | (1ULL << 14) | (1ULL << 15) )
#define STAGE2_BISHOP_VICTIMS_MASK ( (1ULL << 16) | (1ULL << 17) | (1ULL << 18) | (1ULL << 19) | (1ULL << 20) | (1ULL << 21) )
#define STAGE2_KNIGHT_VICTIMS_MASK ( (1ULL << 22) | (1ULL << 23) | (1ULL << 24) | (1ULL << 25) | (1ULL << 26) | (1ULL << 27) )
#define STAGE2_PAWN_VICTIMS_MASK   ( (1ULL << 28) | (1ULL << 30) | (1ULL << 31) | (1ULL << 32) | (1ULL << 33) | (1ULL << 34) )

/* ========================================================================= */
/* STAGE 3 QUIET SUB-GENERATOR PRUNING MASKS (Indices 38..63)                */
/* ========================================================================= */

#define STAGE3_PAWNS_SINGLE_MASK  ( (1ULL << 38) | (1ULL << 45) | (1ULL << 52) | (1ULL << 58) )
#define STAGE3_PAWNS_DOUBLE_MASK  DOUBLE_PAWN_PUSH_MASK
#define STAGE3_PAWNS_ALL_MASK     ( STAGE3_PAWNS_SINGLE_MASK | STAGE3_PAWNS_DOUBLE_MASK )

#define STAGE3_KNIGHTS_MASK       ( (1ULL << 40) | (1ULL << 47) | (1ULL << 54) | (1ULL << 60) )
#define STAGE3_BISHOPS_MASK       ( (1ULL << 41) | (1ULL << 48) | (1ULL << 55) | (1ULL << 61) )
#define STAGE3_ROOKS_MASK         ( (1ULL << 42) | (1ULL << 49) | (1ULL << 56) | (1ULL << 62) )
#define STAGE3_QUEENS_MASK        ( (1ULL << 43) | (1ULL << 50) | (1ULL << 57) | (1ULL << 63) )

typedef struct {
    uint8_t  stage;              /* Current Search Stage (1=TT, 2=Tactical, 3=Quiet) */
    uint8_t  current_gen;        /* Currently executing sub-generator index (0..63) */
    uint8_t  current_flags;      /* Active move flags (FLAG_NORMAL, FLAG_PROMOTION_*, etc.) */
    square_t current_from_sq;    /* Origin square cursor for active sub-generator */
    uint16_t tt_move;            /* Stage 1 Hash move candidate for deduplication */
    bitboard_t tos;              /* Destination target square bitfield cursor */
    bitboard_t froms;            /* Origin piece bitfield cursor */
    uint64_t generator_bitfield; /* 64-bit mask tracking active sub-generators */
} move_picker_t;

/* Perspective-Split Move Dispatch Driver Declarations */
uint16_t octopssp_get_next_move_white(move_picker_t* picker, const board_t* brd, state_info_t* st);
uint16_t octopssp_get_next_move_black(move_picker_t* picker, const board_t* brd, state_info_t* st);

/* Stage Preparation Inline Routines */
static inline void octopssp_prep_stage2_movegens_white(move_picker_t* picker, board_t* brd, state_info_t* st, uint16_t tt_move) {
    if (!picker || !brd) return;
    if (st) {
        if (!st->attacks_dirty) {
            st->saved_pawns_attacks_white   = brd->pawns_attacks_white;
            st->saved_knights_attacks_white = brd->knights_attacks_white;
            st->saved_bishops_attacks_white = brd->bishops_attacks_white;
            st->saved_rooks_attacks_white   = brd->rooks_attacks_white;
            st->saved_queens_attacks_white  = brd->queens_attacks_white;
            st->saved_king_attacks_white    = brd->king_attacks_white;
            st->saved_all_attacks_white     = brd->all_attacks_white;

            st->saved_pawns_attacks_black   = brd->pawns_attacks_black;
            st->saved_knights_attacks_black = brd->knights_attacks_black;
            st->saved_bishops_attacks_black = brd->bishops_attacks_black;
            st->saved_rooks_attacks_black   = brd->rooks_attacks_black;
            st->saved_queens_attacks_black  = brd->queens_attacks_black;
            st->saved_king_attacks_black    = brd->king_attacks_black;
            st->saved_all_attacks_black     = brd->all_attacks_black;

            st->attacks_dirty = 1;

            /* st->last_move was executed by BLACK to reach White's node frame */
            octopssp_update_attack_bitboards_incremental_black(brd, st->last_move, st);
        }
    } else {
        octopssp_update_attack_bitboards_white(brd);
        octopssp_update_attack_bitboards_black(brd);
    }
    octopus_board_update_pins(brd, COLOR_WHITE);

    /* Compute active checkers attacking White King */
    bitboard_t king_bb = brd->king_white;
    if (king_bb) {
        square_t king_sq = (square_t)octopssp_tzcnt_u64(king_bb);
        brd->checkers = (pawn_attacks_white[king_sq] & brd->pawns_black) |
                        (knight_attacks[king_sq] & brd->knights_black) |
                        (bishop_attacks(king_sq, brd) & (brd->bishops_black | brd->queens_black)) |
                        (rook_attacks(king_sq, brd) & (brd->rooks_black | brd->queens_black));
    } else {
        brd->checkers = 0ULL;
    }

    picker->stage = 2;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->current_gen = 0;
    picker->tt_move = tt_move;

    uint64_t mask = STAGE2_TACTICAL_MASK & (~brd->generator_bitfield);

    /* 1. Pawn Promotions: Prune if White has no pawns on Rank 7 */
    if (!(brd->pawns_white & PROMOTION_RANK_white)) {
        mask &= ~STAGE2_PROMOTIONS_MASK;
    }

    /* 2. Castling: Prune if White castling rights are absent */
    uint8_t castling = st ? st->castling_rights : 0x0F;
    if (!(castling & CASTLE_SHORT_RIGHT_white)) {
        mask &= ~STAGE2_CASTLE_SHORT_MASK;
    }
    if (!(castling & CASTLE_LONG_RIGHT_white)) {
        mask &= ~STAGE2_CASTLE_LONG_MASK;
    }

    /* 3. En Passant Pruning: Prune if no en-passant target square exists */
    if (!st || st->en_passant_sq == SQ_NONE) {
        mask &= ~STAGE2_EN_PASSANT_MASK;
    }

    /* 4. Friendly Attacker Piece-Presence Pruning (White) */
    if (!brd->pawns_white)   mask &= ~STAGE2_PAWN_ATTACKERS_MASK;
    if (!brd->knights_white) mask &= ~STAGE2_KNIGHT_ATTACKERS_MASK;
    if (!brd->bishops_white) mask &= ~STAGE2_BISHOP_ATTACKERS_MASK;
    if (!brd->rooks_white)   mask &= ~STAGE2_ROOK_ATTACKERS_MASK;
    if (!brd->queens_white)  mask &= ~STAGE2_QUEEN_ATTACKERS_MASK;

    /* 5. Opponent Victim Piece-Presence Pruning (Black) */
    if (!brd->queens_black)  mask &= ~STAGE2_QUEEN_VICTIMS_MASK;
    if (!brd->rooks_black)   mask &= ~STAGE2_ROOK_VICTIMS_MASK;
    if (!brd->bishops_black) mask &= ~STAGE2_BISHOP_VICTIMS_MASK;
    if (!brd->knights_black) mask &= ~STAGE2_KNIGHT_VICTIMS_MASK;
    if (!brd->pawns_black)   mask &= ~STAGE2_PAWN_VICTIMS_MASK;

    picker->generator_bitfield = mask;
}

static inline void octopssp_prep_stage2_movegens_black(move_picker_t* picker, board_t* brd, state_info_t* st, uint16_t tt_move) {
    if (!picker || !brd) return;
    if (st) {
        if (!st->attacks_dirty) {
            st->saved_pawns_attacks_white   = brd->pawns_attacks_white;
            st->saved_knights_attacks_white = brd->knights_attacks_white;
            st->saved_bishops_attacks_white = brd->bishops_attacks_white;
            st->saved_rooks_attacks_white   = brd->rooks_attacks_white;
            st->saved_queens_attacks_white  = brd->queens_attacks_white;
            st->saved_king_attacks_white    = brd->king_attacks_white;
            st->saved_all_attacks_white     = brd->all_attacks_white;

            st->saved_pawns_attacks_black   = brd->pawns_attacks_black;
            st->saved_knights_attacks_black = brd->knights_attacks_black;
            st->saved_bishops_attacks_black = brd->bishops_attacks_black;
            st->saved_rooks_attacks_black   = brd->rooks_attacks_black;
            st->saved_queens_attacks_black  = brd->queens_attacks_black;
            st->saved_king_attacks_black    = brd->king_attacks_black;
            st->saved_all_attacks_black     = brd->all_attacks_black;

            st->attacks_dirty = 1;

            /* st->last_move was executed by WHITE to reach Black's node frame */
            octopssp_update_attack_bitboards_incremental_white(brd, st->last_move, st);
        }
    } else {
        octopssp_update_attack_bitboards_white(brd);
        octopssp_update_attack_bitboards_black(brd);
    }
    octopus_board_update_pins(brd, COLOR_BLACK);

    /* Compute active checkers attacking Black King */
    bitboard_t king_bb = brd->king_black;
    if (king_bb) {
        square_t king_sq = (square_t)octopssp_tzcnt_u64(king_bb);
        brd->checkers = (pawn_attacks_black[king_sq] & brd->pawns_white) |
                        (knight_attacks[king_sq] & brd->knights_white) |
                        (bishop_attacks(king_sq, brd) & (brd->bishops_white | brd->queens_white)) |
                        (rook_attacks(king_sq, brd) & (brd->rooks_white | brd->queens_white));
    } else {
        brd->checkers = 0ULL;
    }

    picker->stage = 2;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->current_gen = 0;
    picker->tt_move = tt_move;

    uint64_t mask = STAGE2_TACTICAL_MASK & (~brd->generator_bitfield);

    /* 1. Pawn Promotions: Prune if Black has no pawns on Rank 2 */
    if (!(brd->pawns_black & PROMOTION_RANK_black)) {
        mask &= ~STAGE2_PROMOTIONS_MASK;
    }

    /* 2. Castling: Prune if Black castling rights are absent */
    uint8_t castling = st ? st->castling_rights : 0x0F;
    if (!(castling & CASTLE_SHORT_RIGHT_black)) {
        mask &= ~STAGE2_CASTLE_SHORT_MASK;
    }
    if (!(castling & CASTLE_LONG_RIGHT_black)) {
        mask &= ~STAGE2_CASTLE_LONG_MASK;
    }

    /* 3. En Passant Pruning: Prune if no en-passant target square exists */
    if (!st || st->en_passant_sq == SQ_NONE) {
        mask &= ~STAGE2_EN_PASSANT_MASK;
    }

    /* 4. Friendly Attacker Piece-Presence Pruning (Black) */
    if (!brd->pawns_black)   mask &= ~STAGE2_PAWN_ATTACKERS_MASK;
    if (!brd->knights_black) mask &= ~STAGE2_KNIGHT_ATTACKERS_MASK;
    if (!brd->bishops_black) mask &= ~STAGE2_BISHOP_ATTACKERS_MASK;
    if (!brd->rooks_black)   mask &= ~STAGE2_ROOK_ATTACKERS_MASK;
    if (!brd->queens_black)  mask &= ~STAGE2_QUEEN_ATTACKERS_MASK;

    /* 5. Opponent Victim Piece-Presence Pruning (White) */
    if (!brd->queens_white)  mask &= ~STAGE2_QUEEN_VICTIMS_MASK;
    if (!brd->rooks_white)   mask &= ~STAGE2_ROOK_VICTIMS_MASK;
    if (!brd->bishops_white) mask &= ~STAGE2_BISHOP_VICTIMS_MASK;
    if (!brd->knights_white) mask &= ~STAGE2_KNIGHT_VICTIMS_MASK;
    if (!brd->pawns_white)   mask &= ~STAGE2_PAWN_VICTIMS_MASK;

    picker->generator_bitfield = mask;
}

static inline void octopssp_prep_stage3_movegens_white(move_picker_t* picker, board_t* brd, state_info_t* st, uint16_t tt_move) {
    if (!picker || !brd) return;
    if (st) {
        if (!st->attacks_dirty) {
            st->saved_pawns_attacks_white   = brd->pawns_attacks_white;
            st->saved_knights_attacks_white = brd->knights_attacks_white;
            st->saved_bishops_attacks_white = brd->bishops_attacks_white;
            st->saved_rooks_attacks_white   = brd->rooks_attacks_white;
            st->saved_queens_attacks_white  = brd->queens_attacks_white;
            st->saved_king_attacks_white    = brd->king_attacks_white;
            st->saved_all_attacks_white     = brd->all_attacks_white;

            st->saved_pawns_attacks_black   = brd->pawns_attacks_black;
            st->saved_knights_attacks_black = brd->knights_attacks_black;
            st->saved_bishops_attacks_black = brd->bishops_attacks_black;
            st->saved_rooks_attacks_black   = brd->rooks_attacks_black;
            st->saved_queens_attacks_black  = brd->queens_attacks_black;
            st->saved_king_attacks_black    = brd->king_attacks_black;
            st->saved_all_attacks_black     = brd->all_attacks_black;

            st->attacks_dirty = 1;

            /* st->last_move was executed by BLACK to reach White's node frame */
            octopssp_update_attack_bitboards_incremental_black(brd, st->last_move, st);
        }
    } else {
        octopssp_update_attack_bitboards_white(brd);
        octopssp_update_attack_bitboards_black(brd);
    }
    octopus_board_update_pins(brd, COLOR_WHITE);

    /* Compute active checkers attacking White King */
    bitboard_t king_bb = brd->king_white;
    if (king_bb) {
        square_t king_sq = (square_t)octopssp_tzcnt_u64(king_bb);
        brd->checkers = (pawn_attacks_white[king_sq] & brd->pawns_black) |
                        (knight_attacks[king_sq] & brd->knights_black) |
                        (bishop_attacks(king_sq, brd) & (brd->bishops_black | brd->queens_black)) |
                        (rook_attacks(king_sq, brd) & (brd->rooks_black | brd->queens_black));
    } else {
        brd->checkers = 0ULL;
    }

    picker->stage = 3;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->current_gen = 0;
    picker->tt_move = tt_move;

    uint64_t mask = STAGE3_QUIET_MASK & (~brd->generator_bitfield);

    if (brd->pawns_white) {
        if (!(brd->pawns_white & PAWN_START_RANK_white)) {
            mask &= ~STAGE3_PAWNS_DOUBLE_MASK;
        }
    } else {
        mask &= ~STAGE3_PAWNS_ALL_MASK;
    }

    if (!brd->knights_white) {
        mask &= ~STAGE3_KNIGHTS_MASK;
    }
    if (!brd->bishops_white) {
        mask &= ~STAGE3_BISHOPS_MASK;
    }
    if (!brd->rooks_white) {
        mask &= ~STAGE3_ROOKS_MASK;
    }
    if (!brd->queens_white) {
        mask &= ~STAGE3_QUEENS_MASK;
    }

    picker->generator_bitfield = mask;
}

static inline void octopssp_prep_stage3_movegens_black(move_picker_t* picker, board_t* brd, state_info_t* st, uint16_t tt_move) {
    if (!picker || !brd) return;
    if (st) {
        if (!st->attacks_dirty) {
            st->saved_pawns_attacks_white   = brd->pawns_attacks_white;
            st->saved_knights_attacks_white = brd->knights_attacks_white;
            st->saved_bishops_attacks_white = brd->bishops_attacks_white;
            st->saved_rooks_attacks_white   = brd->rooks_attacks_white;
            st->saved_queens_attacks_white  = brd->queens_attacks_white;
            st->saved_king_attacks_white    = brd->king_attacks_white;
            st->saved_all_attacks_white     = brd->all_attacks_white;

            st->saved_pawns_attacks_black   = brd->pawns_attacks_black;
            st->saved_knights_attacks_black = brd->knights_attacks_black;
            st->saved_bishops_attacks_black = brd->bishops_attacks_black;
            st->saved_rooks_attacks_black   = brd->rooks_attacks_black;
            st->saved_queens_attacks_black  = brd->queens_attacks_black;
            st->saved_king_attacks_black    = brd->king_attacks_black;
            st->saved_all_attacks_black     = brd->all_attacks_black;

            st->attacks_dirty = 1;

            /* st->last_move was executed by WHITE to reach Black's node frame */
            octopssp_update_attack_bitboards_incremental_white(brd, st->last_move, st);
        }
    } else {
        octopssp_update_attack_bitboards_white(brd);
        octopssp_update_attack_bitboards_black(brd);
    }
    octopus_board_update_pins(brd, COLOR_BLACK);

    /* Compute active checkers attacking Black King */
    bitboard_t king_bb = brd->king_black;
    if (king_bb) {
        square_t king_sq = (square_t)octopssp_tzcnt_u64(king_bb);
        brd->checkers = (pawn_attacks_black[king_sq] & brd->pawns_white) |
                        (knight_attacks[king_sq] & brd->knights_white) |
                        (bishop_attacks(king_sq, brd) & (brd->bishops_white | brd->queens_white)) |
                        (rook_attacks(king_sq, brd) & (brd->rooks_white | brd->queens_white));
    } else {
        brd->checkers = 0ULL;
    }

    picker->stage = 3;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->current_gen = 0;
    picker->tt_move = tt_move;

    uint64_t mask = STAGE3_QUIET_MASK & (~brd->generator_bitfield);

    if (brd->pawns_black) {
        if (!(brd->pawns_black & PAWN_START_RANK_black)) {
            mask &= ~STAGE3_PAWNS_DOUBLE_MASK;
        }
    } else {
        mask &= ~STAGE3_PAWNS_ALL_MASK;
    }

    if (!brd->knights_black) {
        mask &= ~STAGE3_KNIGHTS_MASK;
    }
    if (!brd->bishops_black) {
        mask &= ~STAGE3_BISHOPS_MASK;
    }
    if (!brd->rooks_black) {
        mask &= ~STAGE3_ROOKS_MASK;
    }
    if (!brd->queens_black) {
        mask &= ~STAGE3_QUEENS_MASK;
    }

    picker->generator_bitfield = mask;
}

static inline void octopssp_prep_stage2_movegens(move_picker_t* picker, board_t* brd, state_info_t* st, uint16_t tt_move) {
    octopssp_prep_stage2_movegens_white(picker, brd, st, tt_move);
}

static inline void octopssp_prep_stage3_movegens(move_picker_t* picker, board_t* brd, state_info_t* st, uint16_t tt_move) {
    octopssp_prep_stage3_movegens_white(picker, brd, st, tt_move);
}

#endif /* OCTOPSSP_MOVEGENS_H */
