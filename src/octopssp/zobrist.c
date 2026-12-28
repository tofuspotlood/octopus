/* src/octopssp/zobrist.c - MT19937-64 Collision-Checked Initialization & Hash Calculation */

#include "zobrist.h"
#include "prng.h"
#include "bitboards.h"
#include <stddef.h>

zobrist_keys_t zobrist;

void octopus_zobrist_init(void) {
    static bool g_zobrist_initialized = false;
    if (g_zobrist_initialized) {
        return;
    }

    mt19937_64_t rng;
    mt19937_64_seed(&rng, ZOBRIST_OPTIMAL_SEED); /* Fixed seed for cross-platform reproducibility */

    /* Typecast the struct instance directly to a flat array */
    uint64_t* flat_keys = (uint64_t*)&zobrist;
    size_t k = 0;

    while (k < ZOBRIST_TOTAL_KEYS) {
        uint64_t candidate = mt19937_64_rand(&rng);

        /* Sentinel Check: Reject 0ULL */
        if (candidate == 0ULL) {
            continue;
        }

        /* Rejection Sampling: Check collision against all previously placed keys */
        bool collision = false;
        for (size_t i = 0; i < k; i++) {
            if (flat_keys[i] == candidate) {
                collision = true;
                break;
            }
        }

        if (!collision) {
            flat_keys[k++] = candidate;
        }
    }

    g_zobrist_initialized = true;
}

uint64_t octopus_zobrist_calculate(const board_t* brd, const state_info_t* st) {
    if (!brd || !st) return 0ULL;

    uint64_t hash = 0ULL;

    /* 1. White Piece-Square Keys */
    bitboard_t wpawns = brd->pawns_white;
    while (wpawns) {
        uint32_t sq = octopssp_tzcnt_u64(wpawns);
        hash ^= zobrist.psq[COLOR_WHITE][PIECE_TYPE_PAWN - 1][sq];
        wpawns = octopssp_blsr_u64(wpawns);
    }
    bitboard_t wknights = brd->knights_white;
    while (wknights) {
        uint32_t sq = octopssp_tzcnt_u64(wknights);
        hash ^= zobrist.psq[COLOR_WHITE][PIECE_TYPE_KNIGHT - 1][sq];
        wknights = octopssp_blsr_u64(wknights);
    }
    bitboard_t wbishops = brd->bishops_white;
    while (wbishops) {
        uint32_t sq = octopssp_tzcnt_u64(wbishops);
        hash ^= zobrist.psq[COLOR_WHITE][PIECE_TYPE_BISHOP - 1][sq];
        wbishops = octopssp_blsr_u64(wbishops);
    }
    bitboard_t wrooks = brd->rooks_white;
    while (wrooks) {
        uint32_t sq = octopssp_tzcnt_u64(wrooks);
        hash ^= zobrist.psq[COLOR_WHITE][PIECE_TYPE_ROOK - 1][sq];
        wrooks = octopssp_blsr_u64(wrooks);
    }
    bitboard_t wqueens = brd->queens_white;
    while (wqueens) {
        uint32_t sq = octopssp_tzcnt_u64(wqueens);
        hash ^= zobrist.psq[COLOR_WHITE][PIECE_TYPE_QUEEN - 1][sq];
        wqueens = octopssp_blsr_u64(wqueens);
    }
    if (brd->king_white) {
        uint32_t sq = octopssp_tzcnt_u64(brd->king_white);
        hash ^= zobrist.psq[COLOR_WHITE][PIECE_TYPE_KING - 1][sq];
    }

    /* 2. Black Piece-Square Keys */
    bitboard_t bpawns = brd->pawns_black;
    while (bpawns) {
        uint32_t sq = octopssp_tzcnt_u64(bpawns);
        hash ^= zobrist.psq[COLOR_BLACK][PIECE_TYPE_PAWN - 1][sq];
        bpawns = octopssp_blsr_u64(bpawns);
    }
    bitboard_t bknights = brd->knights_black;
    while (bknights) {
        uint32_t sq = octopssp_tzcnt_u64(bknights);
        hash ^= zobrist.psq[COLOR_BLACK][PIECE_TYPE_KNIGHT - 1][sq];
        bknights = octopssp_blsr_u64(bknights);
    }
    bitboard_t bbishops = brd->bishops_black;
    while (bbishops) {
        uint32_t sq = octopssp_tzcnt_u64(bbishops);
        hash ^= zobrist.psq[COLOR_BLACK][PIECE_TYPE_BISHOP - 1][sq];
        bbishops = octopssp_blsr_u64(bbishops);
    }
    bitboard_t brooks = brd->rooks_black;
    while (brooks) {
        uint32_t sq = octopssp_tzcnt_u64(brooks);
        hash ^= zobrist.psq[COLOR_BLACK][PIECE_TYPE_ROOK - 1][sq];
        brooks = octopssp_blsr_u64(brooks);
    }
    bitboard_t bqueens = brd->queens_black;
    while (bqueens) {
        uint32_t sq = octopssp_tzcnt_u64(bqueens);
        hash ^= zobrist.psq[COLOR_BLACK][PIECE_TYPE_QUEEN - 1][sq];
        bqueens = octopssp_blsr_u64(bqueens);
    }
    if (brd->king_black) {
        uint32_t sq = octopssp_tzcnt_u64(brd->king_black);
        hash ^= zobrist.psq[COLOR_BLACK][PIECE_TYPE_KING - 1][sq];
    }

    /* 3. Castling Rights */
    if (st->castling_rights <= 15) {
        hash ^= zobrist.castling[st->castling_rights];
    }

    /* 4. En-Passant Target File */
    if (st->en_passant_sq < 64) {
        uint8_t ep_file = st->en_passant_sq % 8;
        hash ^= zobrist.ep_file[ep_file];
    }

    return hash;
}
