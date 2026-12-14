/* =========================================================================
 * src/octopssp/include/movegens.h - MovePicker & Sub-Generator Interface
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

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

/* Perspective Macro Expansion for Attack Bitboard Updaters */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black
#include "attack_impl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

#define PLAYER_COLOR black
#define OPPONENT_COLOR white
#include "attack_impl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

#define NUM_GENERATORS 63

/* Generator Stage Bitmasks (Indices 0..40 for Stage 2, Indices 41..62 for Stage 3) */
#define STAGE2_TACTICAL_MASK 0x000001FFFFFFFFFFULL
#define STAGE3_QUIET_MASK    0x7FFFFE0000000000ULL

/* 16-Bit Move Packing Domain Macros */
#define PACK_MOVE(from, to, flags) \
    ((uint16_t)(((uint16_t)(to) & 0x3F) | (((uint16_t)(from) & 0x3F) << 6) | (((uint16_t)(flags) & 0x0F) << 12)))

#define UNPACK_MOVE_TO(m)    ((uint8_t)((m) & 0x3F))
#define UNPACK_MOVE_FROM(m)  ((uint8_t)(((m) >> 6) & 0x3F))
#define UNPACK_MOVE_FLAGS(m) ((uint8_t)(((m) >> 12) & 0x0F))
#define MOVE_NONE            0x0000U

/* Move Flag Constants */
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

/* MovePicker State Frame (Instantiated per search stack frame) */
typedef struct {
    uint64_t generator_bitfield;  /* Active sub-generator indices (Bits 0..62) */
    bitboard froms;               /* Active origin piece bitboard cursor */
    bitboard tos;                 /* Active destination target squares bitboard cursor */
    uint32_t current_from_sq;     /* Currently selected origin square */
    uint8_t  current_flags;       /* Move flags for active generator (FLAG_NORMAL, etc.) */
    uint8_t  stage;               /* Active MovePicker stage (1..4) */
    uint16_t tt_move;             /* Hash move searched in Stage 1 to deduplicate */
} move_picker_t;

/* Inline Color-Specialized Stage Initializers */
static inline void octopssp_prep_stage2_movegens_white(move_picker_t* picker, board_t* brd, uint16_t tt_move) {
    if (!picker || !brd) return;
    octopssp_update_attack_bitboards_white(brd);
    picker->stage = 2;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->tt_move = tt_move;
    picker->generator_bitfield = STAGE2_TACTICAL_MASK & (~brd->generator_bitfield);
}

static inline void octopssp_prep_stage2_movegens_black(move_picker_t* picker, board_t* brd, uint16_t tt_move) {
    if (!picker || !brd) return;
    octopssp_update_attack_bitboards_black(brd);
    picker->stage = 2;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->tt_move = tt_move;
    picker->generator_bitfield = STAGE2_TACTICAL_MASK & (~brd->generator_bitfield);
}

/* Color-Agnostic Stage Initializers (Default Dual-Refresh Barrier) */
static inline void octopssp_prep_stage2_movegens(move_picker_t* picker, board_t* brd, uint16_t tt_move) {
    if (!picker || !brd) return;
    octopssp_update_attack_bitboards_white(brd);
    octopssp_update_attack_bitboards_black(brd);
    picker->stage = 2;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->tt_move = tt_move;
    picker->generator_bitfield = STAGE2_TACTICAL_MASK & (~brd->generator_bitfield);
}

static inline void octopssp_prep_stage3_movegens(move_picker_t* picker, const board_t* brd, uint16_t tt_move) {
    if (!picker) return;
    picker->stage = 3;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->current_flags = FLAG_NORMAL;
    picker->tt_move = tt_move;
    picker->generator_bitfield = STAGE3_QUIET_MASK & (~brd->generator_bitfield);
}

/* External Color-Specialized Driver Prototypes */
uint16_t octopssp_get_next_move_white(move_picker_t* picker, const board_t* brd, state_info_t* st);
uint16_t octopssp_get_next_move_black(move_picker_t* picker, const board_t* brd, state_info_t* st);

#endif /* OCTOPSSP_MOVEGENS_H */

