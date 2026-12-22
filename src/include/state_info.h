/* ========================================================================= */
/* src/octopssp/include/state_info.h - Search Stack & History State Frame    */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#ifndef OCTOPSSP_STATE_INFO_H
#define OCTOPSSP_STATE_INFO_H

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

#define MAX_DIRTY_PIECES 3

/* Deferred HalfKA NNUE Mutation Log (Logs up to 3 piece tuples per move) */
typedef struct {
    int          dirty_num;                    /* Number of modified pieces (1, 2, or 3) */
    piece_type_t piece[MAX_DIRTY_PIECES];      /* Piece type & color identifier */
    square_t     from_sq[MAX_DIRTY_PIECES];    /* Source square (or SQ_NONE) */
    square_t     to_sq[MAX_DIRTY_PIECES];      /* Destination square (or SQ_NONE) */
} dirty_log_t;

/* StateInfo Stack Frame (Allocated per ply on search stack) */
struct state_info {
    /* 1. Non-Invertible Rule State & History */
    uint64_t            zobrist;               /* 64-bit Zobrist position hash key */
    uint64_t            pawn_key;              /* 64-bit Zobrist pawn structure hash */
    uint64_t            non_pawn_key;          /* 64-bit Zobrist non-pawn material hash */
    uint16_t            last_move;             /* PACKED 16-bit move executed to reach state */
    uint16_t            halfmove_clock;        /* 50-move rule counter (plies since pawn/capture) */
    uint16_t            game_ply;              /* Absolute ply count from root position */
    uint16_t            plies_from_null;       /* Plies elapsed since last null move */
    uint8_t             castling_rights;       /* 4-bit bitmask (WK, WQ, BK, BQ) */
    uint8_t             attacks_dirty;         /* 1 if Stage 2/3 mutated attack bitboards */
    square_t            en_passant_sq;         /* En-passant file target square (or SQ_NONE) */
    piece_type_t        captured_piece;        /* Captured piece type (or PIECE_TYPE_NONE) */

    /* 2. Precomputed Pin & Checker Metadata (Calculated at Node Entry) */
    bitboard            checkers;              /* Active checkers bitmask attacking King */
    bitboard            pinned_pieces;         /* Active color pinned piece bitmask */
    bitboard            pin_ray[64];           /* Precomputed king-to-pinner ray masks per square */

    /* 3. Saved Attack Bitboards (Preserves parent board_t attack masks across Make/Unmake) */
    bitboard_t          saved_pawns_attacks_white;
    bitboard_t          saved_knights_attacks_white;
    bitboard_t          saved_bishops_attacks_white;
    bitboard_t          saved_rooks_attacks_white;
    bitboard_t          saved_queens_attacks_white;
    bitboard_t          saved_king_attacks_white;
    bitboard_t          saved_all_attacks_white;

    bitboard_t          saved_pawns_attacks_black;
    bitboard_t          saved_knights_attacks_black;
    bitboard_t          saved_bishops_attacks_black;
    bitboard_t          saved_rooks_attacks_black;
    bitboard_t          saved_queens_attacks_black;
    bitboard_t          saved_king_attacks_black;
    bitboard_t          saved_all_attacks_black;

    /* 4. Deferred HalfKA NNUE Change Log */
    dirty_log_t         dirty_log;             /* Incremental piece mutation log */

    /* 5. History Stack Linkage */
    struct state_info*  previous;              /* Pointer to parent ply state frame */
};

/* Inline State Frame Initializer */
static inline void octopssp_state_init(state_info_t* st) {
    if (!st) return;
    st->zobrist = 0ULL;
    st->pawn_key = 0ULL;
    st->non_pawn_key = 0ULL;
    st->last_move = MOVE_NONE;
    st->halfmove_clock = 0;
    st->game_ply = 0;
    st->plies_from_null = 0;
    st->castling_rights = 0;
    st->attacks_dirty = 0;
    st->en_passant_sq = SQ_NONE;
    st->captured_piece = PIECE_TYPE_NONE;
    st->checkers = 0ULL;
    st->pinned_pieces = 0ULL;
    for (int i = 0; i < 64; i++) {
        st->pin_ray[i] = 0ULL;
    }

    st->saved_pawns_attacks_white   = 0ULL;
    st->saved_knights_attacks_white = 0ULL;
    st->saved_bishops_attacks_white = 0ULL;
    st->saved_rooks_attacks_white   = 0ULL;
    st->saved_queens_attacks_white  = 0ULL;
    st->saved_king_attacks_white    = 0ULL;
    st->saved_all_attacks_white     = 0ULL;

    st->saved_pawns_attacks_black   = 0ULL;
    st->saved_knights_attacks_black = 0ULL;
    st->saved_bishops_attacks_black = 0ULL;
    st->saved_rooks_attacks_black   = 0ULL;
    st->saved_queens_attacks_black  = 0ULL;
    st->saved_king_attacks_black    = 0ULL;
    st->saved_all_attacks_black     = 0ULL;

    st->dirty_log.dirty_num = 0;
    st->previous = NULL;
}

#endif /* OCTOPSSP_STATE_INFO_H */
