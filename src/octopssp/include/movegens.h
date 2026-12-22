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
    picker->stage = 2;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->current_gen = 0;
    picker->tt_move = tt_move;
    picker->generator_bitfield = STAGE2_TACTICAL_MASK & (~brd->generator_bitfield);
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
    picker->stage = 2;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->current_gen = 0;
    picker->tt_move = tt_move;
    picker->generator_bitfield = STAGE2_TACTICAL_MASK & (~brd->generator_bitfield);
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
    picker->stage = 3;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->current_gen = 0;
    picker->tt_move = tt_move;
    uint64_t mask = STAGE3_QUIET_MASK & (~brd->generator_bitfield);
    if (!(brd->pawns_white & PAWN_START_RANK_white)) {
        mask &= ~DOUBLE_PAWN_PUSH_MASK;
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
    picker->stage = 3;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->current_gen = 0;
    picker->tt_move = tt_move;
    uint64_t mask = STAGE3_QUIET_MASK & (~brd->generator_bitfield);
    if (!(brd->pawns_black & PAWN_START_RANK_black)) {
        mask &= ~DOUBLE_PAWN_PUSH_MASK;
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
