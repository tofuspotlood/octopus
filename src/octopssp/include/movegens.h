/* ========================================================================= */
/* src/octopssp/include/movegens.h - MovePicker & Sub-Generator Interface    */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#ifndef OCTOPSSP_MOVEGENS_H
#define OCTOPSSP_MOVEGENS_H

#include <stdint.h>
#include <stdbool.h>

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

#if __has_include("macro_utils.h")
#include "macro_utils.h"
#elif __has_include("octopssp/macro_utils.h")
#include "octopssp/macro_utils.h"
#else
#include "../macro_utils.h"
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

#define PACK_MOVE(from, to, flags)     ((uint16_t)(((uint16_t)(to) & 0x3F) | (((uint16_t)(from) & 0x3F) << 6) | (((uint16_t)(flags) & 0x0F) << 12)))

#define UNPACK_MOVE_TO(m)    ((uint8_t)((m) & 0x3F))
#define UNPACK_MOVE_FROM(m)  ((uint8_t)(((m) >> 6) & 0x3F))
#define UNPACK_MOVE_FLAGS(m) ((uint8_t)(((m) >> 12) & 0x0F))
#define MOVE_NONE            0x0000U

enum {
    FLAG_NORMAL           = 0,
    FLAG_PROMOTION_KNIGHT = 1,
    FLAG_PROMOTION_BISHOP = 2,
    FLAG_PROMOTION_ROOK   = 3,
    FLAG_PROMOTION_QUEEN  = 4,
    FLAG_EN_PASSANT       = 5,
    FLAG_CASTLE_SHORT     = 6,
    FLAG_CASTLE_LONG      = 7
};

typedef struct {
    uint64_t generator_bitfield;
    bitboard_t froms;
    bitboard_t tos;
    uint32_t current_from_sq;
    uint8_t  current_flags;
    uint8_t  stage;
    uint8_t  current_gen;
    uint8_t  pad;
    uint16_t tt_move;
} move_picker_t;

/* Monolithic Driver Entry Point Function Prototypes */
uint16_t octopssp_get_next_move_white(move_picker_t* picker, const board_t* brd, state_info_t* st);
uint16_t octopssp_get_next_move_black(move_picker_t* picker, const board_t* brd, state_info_t* st);

/* Stage Preparation Helpers with Dual Attack & Pin Synchronizations */

static inline void octopssp_prep_stage2_movegens_white(move_picker_t* picker, board_t* brd, uint16_t tt_move) {
    if (!picker || !brd) return;
    octopssp_update_attack_bitboards_white(brd);
    octopssp_update_attack_bitboards_black(brd);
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

static inline void octopssp_prep_stage2_movegens_black(move_picker_t* picker, board_t* brd, uint16_t tt_move) {
    if (!picker || !brd) return;
    octopssp_update_attack_bitboards_white(brd);
    octopssp_update_attack_bitboards_black(brd);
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

static inline void octopssp_prep_stage3_movegens_white(move_picker_t* picker, board_t* brd, uint16_t tt_move) {
    if (!picker || !brd) return;
    octopssp_update_attack_bitboards_white(brd);
    octopssp_update_attack_bitboards_black(brd);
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

static inline void octopssp_prep_stage3_movegens_black(move_picker_t* picker, board_t* brd, uint16_t tt_move) {
    if (!picker || !brd) return;
    octopssp_update_attack_bitboards_white(brd);
    octopssp_update_attack_bitboards_black(brd);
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

static inline void octopssp_prep_stage2_movegens(move_picker_t* picker, board_t* brd, uint16_t tt_move) {
    if (!picker || !brd) return;
    octopssp_update_attack_bitboards_white(brd);
    octopssp_update_attack_bitboards_black(brd);
    octopus_board_update_pins(brd, COLOR_WHITE);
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

static inline void octopssp_prep_stage3_movegens(move_picker_t* picker, board_t* brd, uint16_t tt_move) {
    if (!picker || !brd) return;
    octopssp_update_attack_bitboards_white(brd);
    octopssp_update_attack_bitboards_black(brd);
    octopus_board_update_pins(brd, COLOR_WHITE);
    octopus_board_update_pins(brd, COLOR_BLACK);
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

#endif /* OCTOPSSP_MOVEGENS_H */
