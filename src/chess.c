/* ========================================================================= */
/* src/chess.c - Layer 2: General Chess Helper Kernel Implementation        */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) + POSIX.1-2008                                   */
/* ========================================================================= */

#define _POSIX_C_SOURCE 200809L

#include "chess.h"
#include "bitboards.h"
#include "zobrist.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define FILE_A_MASK 0x0101010101010101ULL
#define FILE_H_MASK 0x8080808080808080ULL

#if defined(__GNUC__) || defined(__clang__)
#define popcount64(bb) __builtin_popcountll(bb)
#else
static inline int popcount64(bitboard_t bb) {
    int count = 0;
    while (bb) {
        count++;
        bb &= bb - 1;
    }
    return count;
}
#endif

void octopus_board_clear(board_t* brd) {
    if (!brd) return;

    /* Clear White Piece Bitboards */
    brd->pawns_white   = 0ULL;
    brd->knights_white = 0ULL;
    brd->bishops_white = 0ULL;
    brd->rooks_white   = 0ULL;
    brd->queens_white  = 0ULL;
    brd->king_white    = 0ULL;

    /* Clear Black Piece Bitboards */
    brd->pawns_black   = 0ULL;
    brd->knights_black = 0ULL;
    brd->bishops_black = 0ULL;
    brd->rooks_black   = 0ULL;
    brd->queens_black  = 0ULL;
    brd->king_black    = 0ULL;

    /* Clear Occupancies & Rotated Line Slices */
    brd->all_pieces_white = 0ULL;
    brd->all_pieces_black = 0ULL;
    brd->all_pieces       = 0ULL;
    brd->file_pieces      = 0ULL;
    brd->a1h8_pieces      = 0ULL;
    brd->a8h1_pieces      = 0ULL;

    /* Clear Per-Piece and Aggregated Attacks */
    brd->pawns_attacks_white   = 0ULL;
    brd->knights_attacks_white = 0ULL;
    brd->bishops_attacks_white = 0ULL;
    brd->rooks_attacks_white   = 0ULL;
    brd->queens_attacks_white  = 0ULL;
    brd->king_attacks_white    = 0ULL;

    brd->pawns_attacks_black   = 0ULL;
    brd->knights_attacks_black = 0ULL;
    brd->bishops_attacks_black = 0ULL;
    brd->rooks_attacks_black   = 0ULL;
    brd->queens_attacks_black  = 0ULL;
    brd->king_attacks_black    = 0ULL;

    brd->all_attacks_white     = 0ULL;
    brd->all_attacks_black     = 0ULL;

    /* Clear Metadata, Hashes & Generator Bitfield */
    brd->pinned_pieces      = 0ULL;
    brd->zobrist            = 0ULL;
    brd->generator_bitfield = 0ULL;

    for (int i = 0; i < 64; i++) {
        brd->pin_ray[i] = 0ULL;
    }
}

void octopus_board_update_attacks(board_t* brd, color_t side) {
    if (!brd) return;

    if (side == COLOR_WHITE) {
        /* 1. Pawns: 2-Shift Bitwise Parallel Attacks */
        brd->pawns_attacks_white = ((brd->pawns_white & ~FILE_A_MASK) << 7) |
                                   ((brd->pawns_white & ~FILE_H_MASK) << 9);

        /* 2. Knights: Bit-Scan Popcount Loop over Table Lookups */
        brd->knights_attacks_white = 0ULL;
        bitboard_t knights = brd->knights_white;
        while (knights) {
            uint32_t sq = (uint32_t)_tzcnt_u64(knights);
            brd->knights_attacks_white |= knight_attacks[sq];
            knights = _blsr_u64(knights);
        }

        /* 3. King: Direct Table Lookup */
        brd->king_attacks_white = brd->king_white ? king_attacks[(uint32_t)_tzcnt_u64(brd->king_white)] : 0ULL;

        /* 4. Bishops: Rotated Line-Slicing */
        brd->bishops_attacks_white = 0ULL;
        bitboard_t bishops = brd->bishops_white;
        while (bishops) {
            uint32_t sq = (uint32_t)_tzcnt_u64(bishops);
            brd->bishops_attacks_white |= bishop_attacks(sq, brd);
            bishops = _blsr_u64(bishops);
        }

        /* 5. Rooks: Rotated Line-Slicing */
        brd->rooks_attacks_white = 0ULL;
        bitboard_t rooks = brd->rooks_white;
        while (rooks) {
            uint32_t sq = (uint32_t)_tzcnt_u64(rooks);
            brd->rooks_attacks_white |= rook_attacks(sq, brd);
            rooks = _blsr_u64(rooks);
        }

        /* 6. Queens: Rotated Line-Slicing */
        brd->queens_attacks_white = 0ULL;
        bitboard_t queens = brd->queens_white;
        while (queens) {
            uint32_t sq = (uint32_t)_tzcnt_u64(queens);
            brd->queens_attacks_white |= queen_attacks(sq, brd);
            queens = _blsr_u64(queens);
        }

        /* 7. Aggregate Total Attack Coverage via ALU OR Chain */
        brd->all_attacks_white = brd->pawns_attacks_white   |
                                 brd->knights_attacks_white |
                                 brd->bishops_attacks_white |
                                 brd->rooks_attacks_white   |
                                 brd->queens_attacks_white  |
                                 brd->king_attacks_white;
    } else {
        /* 1. Black Pawns */
        brd->pawns_attacks_black = ((brd->pawns_black & ~FILE_H_MASK) >> 7) |
                                   ((brd->pawns_black & ~FILE_A_MASK) >> 9);

        /* 2. Black Knights */
        brd->knights_attacks_black = 0ULL;
        bitboard_t knights = brd->knights_black;
        while (knights) {
            uint32_t sq = (uint32_t)_tzcnt_u64(knights);
            brd->knights_attacks_black |= knight_attacks[sq];
            knights = _blsr_u64(knights);
        }

        /* 3. Black King */
        brd->king_attacks_black = brd->king_black ? king_attacks[(uint32_t)_tzcnt_u64(brd->king_black)] : 0ULL;

        /* 4. Black Bishops */
        brd->bishops_attacks_black = 0ULL;
        bitboard_t bishops = brd->bishops_black;
        while (bishops) {
            uint32_t sq = (uint32_t)_tzcnt_u64(bishops);
            brd->bishops_attacks_black |= bishop_attacks(sq, brd);
            bishops = _blsr_u64(bishops);
        }

        /* 5. Black Rooks */
        brd->rooks_attacks_black = 0ULL;
        bitboard_t rooks = brd->rooks_black;
        while (rooks) {
            uint32_t sq = (uint32_t)_tzcnt_u64(rooks);
            brd->rooks_attacks_black |= rook_attacks(sq, brd);
            rooks = _blsr_u64(rooks);
        }

        /* 6. Black Queens */
        brd->queens_attacks_black = 0ULL;
        bitboard_t queens = brd->queens_black;
        while (queens) {
            uint32_t sq = (uint32_t)_tzcnt_u64(queens);
            brd->queens_attacks_black |= queen_attacks(sq, brd);
            queens = _blsr_u64(queens);
        }

        /* 7. Aggregate Total Attack Coverage via ALU OR Chain */
        brd->all_attacks_black = brd->pawns_attacks_black   |
                                 brd->knights_attacks_black |
                                 brd->bishops_attacks_black |
                                 brd->rooks_attacks_black   |
                                 brd->queens_attacks_black  |
                                 brd->king_attacks_black;
    }
}

void octopus_board_update_pins(board_t* brd, color_t side) {
    if (!brd) return;

    bitboard_t own_pieces = (side == COLOR_WHITE) ? brd->all_pieces_white : brd->all_pieces_black;

    /* 1. Clear pinned_pieces bitmask ONLY for this side's friendly pieces */
    brd->pinned_pieces &= ~own_pieces;

    /* Purge abandoned pin bits on empty squares */
    brd->pinned_pieces &= brd->all_pieces;

    /* 2. Clear pin_ray array entries for empty squares and friendly pieces */
    for (int sq = 0; sq < 64; sq++) {
        if (!(brd->all_pieces & (1ULL << sq)) || (own_pieces & (1ULL << sq))) {
            brd->pin_ray[sq] = 0ULL;
        }
    }

    bitboard_t king_bb = (side == COLOR_WHITE) ? brd->king_white : brd->king_black;
    if (!king_bb) return;

    uint32_t king_sq = (uint32_t)_tzcnt_u64(king_bb);

    bitboard_t rooks_queens   = (side == COLOR_WHITE) ? (brd->rooks_black | brd->queens_black) : (brd->rooks_white | brd->queens_white);
    bitboard_t bishops_queens = (side == COLOR_WHITE) ? (brd->bishops_black | brd->queens_black) : (brd->bishops_white | brd->queens_white);

    /* Candidate pinners are enemy sliding pieces aligned with king_sq along unblocked rays */
    bitboard_t candidate_pinners = (rooks_queens   & (rank_attacks[0][king_sq] | file_attacks[0][king_sq])) |
                                   (bishops_queens & (a1h8_attacks[0][king_sq] | a8h1_attacks[0][king_sq]));

    while (candidate_pinners) {
        uint32_t pinner_sq = (uint32_t)_tzcnt_u64(candidate_pinners);
        bitboard_t ray = ray_between[king_sq][pinner_sq];

        bitboard_t blockers = ray & brd->all_pieces;
        if (octopssp_popcnt_u64(blockers) == 1 && (blockers & own_pieces)) {
            uint32_t pinned_sq = (uint32_t)_tzcnt_u64(blockers);
            brd->pinned_pieces |= (1ULL << pinned_sq);
            brd->pin_ray[pinned_sq] = ray | (1ULL << pinner_sq);
        }

        candidate_pinners = _blsr_u64(candidate_pinners);
    }
}

void octopus_board_set_piece(board_t* brd, square_t sq, piece_type_t piece, color_t color) {
    if (!brd || sq >= 64) return;

    bitboard_t mask = (1ULL << sq);
    bitboard_t inv_mask = ~mask;

    /* 1. Clear existing piece on target square across ALL piece bitboards */
    brd->pawns_white   &= inv_mask;
    brd->knights_white &= inv_mask;
    brd->bishops_white &= inv_mask;
    brd->rooks_white   &= inv_mask;
    brd->queens_white  &= inv_mask;
    brd->king_white    &= inv_mask;

    brd->pawns_black   &= inv_mask;
    brd->knights_black &= inv_mask;
    brd->bishops_black &= inv_mask;
    brd->rooks_black   &= inv_mask;
    brd->queens_black  &= inv_mask;
    brd->king_black    &= inv_mask;

    /* 2. Set piece on specific bitboard if piece type and color are valid */
    if (piece != PIECE_TYPE_NONE && color != COLOR_NONE) {
        if (color == COLOR_WHITE) {
            switch (piece) {
                case PIECE_TYPE_PAWN:   brd->pawns_white   |= mask; break;
                case PIECE_TYPE_KNIGHT: brd->knights_white |= mask; break;
                case PIECE_TYPE_BISHOP: brd->bishops_white |= mask; break;
                case PIECE_TYPE_ROOK:   brd->rooks_white   |= mask; break;
                case PIECE_TYPE_QUEEN:  brd->queens_white  |= mask; break;
                case PIECE_TYPE_KING:   brd->king_white    |= mask; break;
                default: break;
            }
        } else if (color == COLOR_BLACK) {
            switch (piece) {
                case PIECE_TYPE_PAWN:   brd->pawns_black   |= mask; break;
                case PIECE_TYPE_KNIGHT: brd->knights_black |= mask; break;
                case PIECE_TYPE_BISHOP: brd->bishops_black |= mask; break;
                case PIECE_TYPE_ROOK:   brd->rooks_black   |= mask; break;
                case PIECE_TYPE_QUEEN:  brd->queens_black  |= mask; break;
                case PIECE_TYPE_KING:   brd->king_black    |= mask; break;
                default: break;
            }
        }
    }

    /* 3. Synchronize Color & Total Occupancies */
    brd->all_pieces_white = brd->pawns_white | brd->knights_white |
                            brd->bishops_white | brd->rooks_white |
                            brd->queens_white | brd->king_white;

    brd->all_pieces_black = brd->pawns_black | brd->knights_black |
                            brd->bishops_black | brd->rooks_black |
                            brd->queens_black | brd->king_black;

    brd->all_pieces = brd->all_pieces_white | brd->all_pieces_black;

    /* 4. Synchronize Rotated Line-Slicing Occupancies */
    brd->file_pieces = 0ULL;
    brd->a1h8_pieces = 0ULL;
    brd->a8h1_pieces = 0ULL;

    for (int s = 0; s < 64; s++) {
        if (brd->all_pieces & (1ULL << s)) {
            brd->file_pieces |= file_lomask[s];
            brd->a1h8_pieces |= a1h8_lomask[s];
            brd->a8h1_pieces |= a8h1_lomask[s];
        }
    }

    /* 5. Update Attack Bitboards for both sides */
    octopus_board_update_attacks(brd, COLOR_WHITE);
    octopus_board_update_attacks(brd, COLOR_BLACK);

    /* 6. Update Pins for both White and Black */
    brd->pinned_pieces = 0ULL;
    for (int i = 0; i < 64; i++) brd->pin_ray[i] = 0ULL;
    octopus_board_update_pins(brd, COLOR_WHITE);
    octopus_board_update_pins(brd, COLOR_BLACK);
}

bool octopus_board_check(const board_t* brd) {
    if (!brd) return false;

    /* 1. Recalculate Color Occupancies */
    bitboard_t calc_white = brd->pawns_white | brd->knights_white |
                             brd->bishops_white | brd->rooks_white |
                             brd->queens_white | brd->king_white;

    bitboard_t calc_black = brd->pawns_black | brd->knights_black |
                             brd->bishops_black | brd->rooks_black |
                             brd->queens_black | brd->king_black;

    if (brd->all_pieces_white != calc_white) return false;
    if (brd->all_pieces_black != calc_black) return false;

    /* 2. Recalculate Total Occupancy & Color Disjointness */
    bitboard_t calc_all = calc_white | calc_black;
    if (brd->all_pieces != calc_all) return false;
    if ((calc_white & calc_black) != 0ULL) return false;

    /* 3. Disjointness Across All 12 Piece Bitboards */
    bitboard_t pieces[12] = {
        brd->pawns_white, brd->knights_white, brd->bishops_white,
        brd->rooks_white, brd->queens_white,  brd->king_white,
        brd->pawns_black, brd->knights_black, brd->bishops_black,
        brd->rooks_black, brd->queens_black,  brd->king_black
    };

    bitboard_t accumulated = 0ULL;
    for (int i = 0; i < 12; i++) {
        if ((accumulated & pieces[i]) != 0ULL) return false;
        accumulated |= pieces[i];
    }

    /* 4. Recalculate Rotated Line-Slicing Bitboards */
    bitboard_t calc_file = 0ULL;
    bitboard_t calc_a1h8 = 0ULL;
    bitboard_t calc_a8h1 = 0ULL;

    for (int s = 0; s < 64; s++) {
        if (brd->all_pieces & (1ULL << s)) {
            calc_file |= file_lomask[s];
            calc_a1h8 |= a1h8_lomask[s];
            calc_a8h1 |= a8h1_lomask[s];
        }
    }

    if (brd->file_pieces != calc_file) return false;
    if (brd->a1h8_pieces != calc_a1h8) return false;
    if (brd->a8h1_pieces != calc_a8h1) return false;

    /* 5. King Count Check (Exactly 1 White King and 1 Black King) */
    if (popcount64(brd->king_white) != 1) return false;
    if (popcount64(brd->king_black) != 1) return false;

    /* 6. Attack Coverage Check */
    board_t temp = *brd;
    octopus_board_update_attacks(&temp, COLOR_WHITE);
    octopus_board_update_attacks(&temp, COLOR_BLACK);

    if (brd->pawns_attacks_white   != temp.pawns_attacks_white)   return false;
    if (brd->knights_attacks_white != temp.knights_attacks_white) return false;
    if (brd->bishops_attacks_white != temp.bishops_attacks_white) return false;
    if (brd->rooks_attacks_white   != temp.rooks_attacks_white)   return false;
    if (brd->queens_attacks_white  != temp.queens_attacks_white)  return false;
    if (brd->king_attacks_white    != temp.king_attacks_white)    return false;
    if (brd->all_attacks_white     != temp.all_attacks_white)     return false;

    if (brd->pawns_attacks_black   != temp.pawns_attacks_black)   return false;
    if (brd->knights_attacks_black != temp.knights_attacks_black) return false;
    if (brd->bishops_attacks_black != temp.bishops_attacks_black) return false;
    if (brd->rooks_attacks_black   != temp.rooks_attacks_black)   return false;
    if (brd->queens_attacks_black  != temp.queens_attacks_black)  return false;
    if (brd->king_attacks_black    != temp.king_attacks_black)    return false;
    if (brd->all_attacks_black     != temp.all_attacks_black)     return false;

    /* 7. Pin Coverage Check */
    board_t temp_pin = *brd;
    temp_pin.pinned_pieces = 0ULL;
    for (int s = 0; s < 64; s++) {
        temp_pin.pin_ray[s] = 0ULL;
    }
    octopus_board_update_pins(&temp_pin, COLOR_WHITE);
    octopus_board_update_pins(&temp_pin, COLOR_BLACK);

    if (brd->pinned_pieces != temp_pin.pinned_pieces) return false;
    for (int s = 0; s < 64; s++) {
        if (brd->pin_ray[s] != temp_pin.pin_ray[s]) return false;
    }

    return true;
}

/* Private internal helper: parses piece placement tokens into board_t piece bitboards */
static bool parse_piece_placement(const char* fen_str, board_t* brd) {
    if (!fen_str || !brd) return false;

    octopus_board_clear(brd);

    const char* p = fen_str;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p == '\0' || *p == '#') return false;

    int rank = 7;
    int file = 0;

    while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
        char c = *p++;
        if (c == '/') {
            rank--;
            file = 0;
            if (rank < 0) break;
        } else if (c >= '1' && c <= '8') {
            file += (c - '0');
        } else {
            if (file >= 8 || rank < 0) continue;
            square_t sq = (square_t)(rank * 8 + file);
            color_t col = (c >= 'A' && c <= 'Z') ? COLOR_WHITE : COLOR_BLACK;
            char char_lower = (char)tolower((unsigned char)c);
            piece_type_t pc = PIECE_TYPE_NONE;

            switch (char_lower) {
                case 'p': pc = PIECE_TYPE_PAWN; break;
                case 'n': pc = PIECE_TYPE_KNIGHT; break;
                case 'b': pc = PIECE_TYPE_BISHOP; break;
                case 'r': pc = PIECE_TYPE_ROOK; break;
                case 'q': pc = PIECE_TYPE_QUEEN; break;
                case 'k': pc = PIECE_TYPE_KING; break;
                default: break;
            }

            if (pc != PIECE_TYPE_NONE) {
                octopus_board_set_piece(brd, sq, pc, col);
            }
            file++;
        }
    }

    return (brd->king_white != 0ULL && brd->king_black != 0ULL);
}

bool octopus_set_board_fen(const char* fen_str, board_t* brd, state_info_t* st) {
    if (!fen_str || !brd || !st) return false;

    /* 1. Delegate piece placement parsing & king presence verification to internal static helper */
    if (!parse_piece_placement(fen_str, brd)) {
        return false;
    }

    /* 2. Initialize search stack state info frame */
    octopssp_state_init(st);

    /* 3. Tokenize FEN metadata fields */
    char fen_copy[512];
    strncpy(fen_copy, fen_str, sizeof(fen_copy) - 1);
    fen_copy[sizeof(fen_copy) - 1] = '\0';

    char* token_context = NULL;
    char* placement_tok = strtok_r(fen_copy, " ", &token_context);
    char* active_tok    = strtok_r(NULL, " ", &token_context);
    char* castling_tok  = strtok_r(NULL, " ", &token_context);
    char* ep_tok        = strtok_r(NULL, " ", &token_context);
    char* halfmove_tok  = strtok_r(NULL, " ", &token_context);
    char* fullmove_tok  = strtok_r(NULL, " ", &token_context);

    if (!placement_tok || !active_tok) {
        return false;
    }

    /* 4. Parse Active Side to Move */
    color_t active_color = (active_tok[0] == 'b' || active_tok[0] == 'B') ? COLOR_BLACK : COLOR_WHITE;

    /* 5. Parse Castling Rights */
    uint8_t castling = 0;
    if (castling_tok && strcmp(castling_tok, "-") != 0) {
        if (strchr(castling_tok, 'K')) castling |= CASTLE_WK_MASK;
        if (strchr(castling_tok, 'Q')) castling |= CASTLE_WQ_MASK;
        if (strchr(castling_tok, 'k')) castling |= CASTLE_BK_MASK;
        if (strchr(castling_tok, 'q')) castling |= CASTLE_BQ_MASK;
    }
    st->castling_rights = castling;

    /* 6. Parse En-Passant Target Square */
    if (ep_tok && strcmp(ep_tok, "-") != 0 && strlen(ep_tok) >= 2) {
        int ep_f = ep_tok[0] - 'a';
        int ep_r = ep_tok[1] - '1';
        if (ep_f >= 0 && ep_f < 8 && ep_r >= 0 && ep_r < 8) {
            st->en_passant_sq = (square_t)(ep_r * 8 + ep_f);
        } else {
            st->en_passant_sq = SQ_NONE;
        }
    } else {
        st->en_passant_sq = SQ_NONE;
    }

    /* 7. Parse Halfmove Clock & Fullmove Number */
    uint16_t hm = halfmove_tok ? (uint16_t)atoi(halfmove_tok) : 0;
    uint16_t fm = fullmove_tok ? (uint16_t)atoi(fullmove_tok) : 1;
    if (fm < 1) fm = 1;

    st->halfmove_clock = hm;
    st->game_ply = (uint16_t)((fm - 1) * 2 + (active_color == COLOR_BLACK ? 1 : 0));

    /* 8. Recalculate 792-Key Zobrist Signature & Verify Board Invariants */
    uint64_t zob = octopus_zobrist_calculate(brd, st);
    brd->zobrist = zob;
    st->zobrist = zob;

    return octopus_board_check(brd);
}

void octopus_get_board_fen(const board_t* brd, const state_info_t* st, char* out_buf, size_t buf_len) {
    if (!brd || !st || !out_buf || buf_len == 0) return;

    static const char piece_chars[7][2] = {
        {'.', '.'}, {'P', 'p'}, {'N', 'n'}, {'B', 'b'}, {'R', 'r'}, {'Q', 'q'}, {'K', 'k'}
    };

    char placement[128];
    size_t pos = 0;

    for (int rank = 7; rank >= 0; --rank) {
        int empty_count = 0;
        for (int file = 0; file < 8; ++file) {
            square_t sq = (square_t)(rank * 8 + file);
            bitboard_t mask = 1ULL << sq;

            if (brd->all_pieces & mask) {
                if (empty_count > 0) {
                    pos += snprintf(placement + pos, sizeof(placement) - pos, "%d", empty_count);
                    empty_count = 0;
                }
                piece_type_t pc = PIECE_TYPE_NONE;
                color_t col = COLOR_WHITE;
                if (brd->all_pieces_white & mask) {
                    col = COLOR_WHITE;
                    if (brd->pawns_white & mask) pc = PIECE_TYPE_PAWN;
                    else if (brd->knights_white & mask) pc = PIECE_TYPE_KNIGHT;
                    else if (brd->bishops_white & mask) pc = PIECE_TYPE_BISHOP;
                    else if (brd->rooks_white & mask) pc = PIECE_TYPE_ROOK;
                    else if (brd->queens_white & mask) pc = PIECE_TYPE_QUEEN;
                    else if (brd->king_white & mask) pc = PIECE_TYPE_KING;
                } else {
                    col = COLOR_BLACK;
                    if (brd->pawns_black & mask) pc = PIECE_TYPE_PAWN;
                    else if (brd->knights_black & mask) pc = PIECE_TYPE_KNIGHT;
                    else if (brd->bishops_black & mask) pc = PIECE_TYPE_BISHOP;
                    else if (brd->rooks_black & mask) pc = PIECE_TYPE_ROOK;
                    else if (brd->queens_black & mask) pc = PIECE_TYPE_QUEEN;
                    else if (brd->king_black & mask) pc = PIECE_TYPE_KING;
                }
                placement[pos++] = piece_chars[pc][col];
            } else {
                empty_count++;
            }
        }
        if (empty_count > 0) {
            pos += snprintf(placement + pos, sizeof(placement) - pos, "%d", empty_count);
        }
        if (rank > 0) {
            placement[pos++] = '/';
        }
    }
    placement[pos] = '\0';

    color_t active_color = (st->game_ply % 2 == 1) ? COLOR_BLACK : COLOR_WHITE;
    const char* active_str = (active_color == COLOR_BLACK) ? "b" : "w";

    char castling_str[16];
    size_t c_pos = 0;
    if (st->castling_rights & CASTLE_WK_MASK) castling_str[c_pos++] = 'K';
    if (st->castling_rights & CASTLE_WQ_MASK) castling_str[c_pos++] = 'Q';
    if (st->castling_rights & CASTLE_BK_MASK) castling_str[c_pos++] = 'k';
    if (st->castling_rights & CASTLE_BQ_MASK) castling_str[c_pos++] = 'q';
    if (c_pos == 0) castling_str[c_pos++] = '-';
    castling_str[c_pos] = '\0';

    char ep_str[16];
    if (st->en_passant_sq < 64) {
        snprintf(ep_str, sizeof(ep_str), "%c%d", 'a' + (st->en_passant_sq % 8), 1 + (st->en_passant_sq / 8));
    } else {
        snprintf(ep_str, sizeof(ep_str), "-");
    }

    uint16_t fullmove = (uint16_t)(st->game_ply / 2 + 1);

    snprintf(out_buf, buf_len, "%s %s %s %s %u %u",
             placement, active_str, castling_str, ep_str,
             st->halfmove_clock, fullmove);
}

uint8_t octopus_get_oriented_piece_and_sq(const board_t* brd, square_t sq, color_t perspective, square_t* out_sq) {
    if (!brd || sq >= 64 || !out_sq) return 0;

    bitboard_t mask = 1ULL << sq;
    bool is_white = (brd->all_pieces_white & mask) != 0ULL;

    piece_type_t pt = PIECE_TYPE_NONE;
    if ((brd->pawns_white | brd->pawns_black) & mask)          pt = PIECE_TYPE_PAWN;
    else if ((brd->knights_white | brd->knights_black) & mask) pt = PIECE_TYPE_KNIGHT;
    else if ((brd->bishops_white | brd->bishops_black) & mask) pt = PIECE_TYPE_BISHOP;
    else if ((brd->rooks_white | brd->rooks_black) & mask)     pt = PIECE_TYPE_ROOK;
    else if ((brd->queens_white | brd->queens_black) & mask)    pt = PIECE_TYPE_QUEEN;
    else if ((brd->king_white | brd->king_black) & mask)      pt = PIECE_TYPE_KING;

    if (pt == PIECE_TYPE_NONE) return 0;

    square_t king_sq = (perspective == COLOR_WHITE)
        ? (square_t)octopssp_tzcnt_u64(brd->king_white ? brd->king_white : 1ULL)
        : (square_t)octopssp_tzcnt_u64(brd->king_black ? brd->king_black : 1ULL);

    if (king_sq > SQ_H8) {
        king_sq = (perspective == COLOR_WHITE) ? SQ_E1 : SQ_E8;
    }

    bool h = (king_sq % 8) < 4;

    if (perspective == COLOR_WHITE) {
        *out_sq = h ? (square_t)(sq ^ 7) : sq;
        return is_white ? (uint8_t)pt : (uint8_t)(pt + 6);
    } else {
        square_t flipped = (square_t)(sq ^ 56);
        *out_sq = h ? (square_t)(flipped ^ 7) : flipped;
        return (!is_white) ? (uint8_t)pt : (uint8_t)(pt + 6);
    }
}


void octopus_move_to_uci_str(uint16_t move, char* out_str) {
    if (!out_str) return;
    if (move == MOVE_NONE) {
        out_str[0] = '0';
        out_str[1] = '0';
        out_str[2] = '0';
        out_str[3] = '0';
        out_str[4] = '\0';
        return;
    }

    uint8_t from_sq = UNPACK_MOVE_FROM(move);
    uint8_t to_sq   = UNPACK_MOVE_TO(move);
    uint8_t flags   = UNPACK_MOVE_FLAGS(move);

    out_str[0] = 'a' + (from_sq & 7);
    out_str[1] = '1' + (from_sq >> 3);
    out_str[2] = 'a' + (to_sq & 7);
    out_str[3] = '1' + (to_sq >> 3);

    if (flags == FLAG_PROMOTION_KNIGHT) {
        out_str[4] = 'n';
        out_str[5] = '\0';
    } else if (flags == FLAG_PROMOTION_BISHOP) {
        out_str[4] = 'b';
        out_str[5] = '\0';
    } else if (flags == FLAG_PROMOTION_ROOK) {
        out_str[4] = 'r';
        out_str[5] = '\0';
    } else if (flags == FLAG_PROMOTION_QUEEN) {
        out_str[4] = 'q';
        out_str[5] = '\0';
    } else {
        out_str[4] = '\0';
    }
}
