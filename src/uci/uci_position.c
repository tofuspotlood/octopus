/* =========================================================================
 * src/uci/uci_position.c - Layer 7-a: Position Management & FEN Engine
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11) + POSIX.1-2008
 * ========================================================================= */

#define _POSIX_C_SOURCE 200809L

#include "uci_position.h"
#include "uci.h"
#include "literals.h"
#include "bitboards.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* Static 792 Zobrist Pseudo-Random Key Arrays */
static bool g_zobrist_initialized = false;
static uint64_t zobrist_psq[7][2][64];
static uint64_t zobrist_castling[16];
static uint64_t zobrist_ep_file[8];

static uint64_t splitmix64_next(uint64_t* state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static void octopus_zobrist_init_keys(void) {
    if (g_zobrist_initialized) return;
    uint64_t rng = 0x1080d0008888ULL;

    for (int pc = 1; pc <= 6; ++pc) {
        for (int col = 0; col < 2; ++col) {
            for (int sq = 0; sq < 64; ++sq) {
                zobrist_psq[pc][col][sq] = splitmix64_next(&rng);
            }
        }
    }

    for (int cr = 0; cr < 16; ++cr) {
        zobrist_castling[cr] = splitmix64_next(&rng);
    }

    for (int f = 0; f < 8; ++f) {
        zobrist_ep_file[f] = splitmix64_next(&rng);
    }

    g_zobrist_initialized = true;
}

uint64_t octopus_zobrist_calculate(const board_t* brd, const state_info_t* st) {
    if (!g_zobrist_initialized) {
        octopus_zobrist_init_keys();
    }
    if (!brd || !st) return 0ULL;

    uint64_t hash = 0ULL;

    for (square_t sq = 0; sq < 64; ++sq) {
        bitboard_t mask = 1ULL << sq;
        if (brd->all_pieces & mask) {
            piece_type_t pc = PIECE_TYPE_NONE;
            color_t col = COLOR_NONE;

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

            if (pc >= 1 && pc <= 6 && col != COLOR_NONE) {
                hash ^= zobrist_psq[pc][col][sq];
            }
        }
    }

    if (st->castling_rights <= 15) {
        hash ^= zobrist_castling[st->castling_rights];
    }

    if (st->en_passant_sq < 64) {
        uint8_t ep_file = st->en_passant_sq % 8;
        hash ^= zobrist_ep_file[ep_file];
    }

    return hash;
}

bool octopus_fen_parse(const char* fen_str, board_t* brd, state_info_t* st) {
    if (!fen_str || !brd || !st) return false;

    octopus_board_clear(brd);
    octopssp_state_init(st);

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

    /* 1. Parse Board Piece Placement */
    int rank = 7;
    int file = 0;

    for (size_t i = 0; placement_tok[i] != '\0'; ++i) {
        char c = placement_tok[i];
        if (c == '/') {
            rank--;
            file = 0;
            if (rank < 0) break;
        } else if (c >= '1' && c <= '8') {
            file += (c - '0');
        } else {
            if (file >= 8 || rank < 0) continue;
            square_t sq = (square_t)(rank * 8 + file);
            color_t col = isupper((unsigned char)c) ? COLOR_WHITE : COLOR_BLACK;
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

    /* 2. Parse Active Side to Move */
    color_t active_color = (active_tok[0] == 'b' || active_tok[0] == 'B') ? COLOR_BLACK : COLOR_WHITE;

    /* 3. Parse Castling Rights */
    uint8_t castling = 0;
    if (castling_tok && strcmp(castling_tok, "-") != 0) {
        if (strchr(castling_tok, 'K')) castling |= CASTLE_WK_MASK;
        if (strchr(castling_tok, 'Q')) castling |= CASTLE_WQ_MASK;
        if (strchr(castling_tok, 'k')) castling |= CASTLE_BK_MASK;
        if (strchr(castling_tok, 'q')) castling |= CASTLE_BQ_MASK;
    }
    st->castling_rights = castling;

    /* 4. Parse En-Passant Target Square */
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

    /* 5. Parse Halfmove Clock & Fullmove Number */
    uint16_t hm = halfmove_tok ? (uint16_t)atoi(halfmove_tok) : 0;
    uint16_t fm = fullmove_tok ? (uint16_t)atoi(fullmove_tok) : 1;
    if (fm < 1) fm = 1;

    st->halfmove_clock = hm;
    st->game_ply = (uint16_t)((fm - 1) * 2 + (active_color == COLOR_BLACK ? 1 : 0));

    /* 6. Recalculate 792-Key Zobrist Signature & Verify Board Invariants */
    uint64_t zob = octopus_zobrist_calculate(brd, st);
    brd->zobrist = zob;
    st->zobrist = zob;

    return octopus_board_check(brd);
}

void octopus_fen_export(const board_t* brd, const state_info_t* st, char* out_buf, size_t buf_len) {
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

void octopus_uci_cmd_position(const char* args_str) {
    if (!args_str) return;

    uci_state_t* state = octopus_uci_get_state();
    if (!state) return;

    /* Make writable local copy of args_str to guarantee const-safety and prevent SIGSEGV on string literals */
    char args_copy[2048];
    strncpy(args_copy, args_str, sizeof(args_copy) - 1);
    args_copy[sizeof(args_copy) - 1] = '\0';

    /* Trim leading whitespace */
    char* trimmed = args_copy;
    while (*trimmed && isspace((unsigned char)*trimmed)) trimmed++;

    if (*trimmed == '\0') {
        octopus_uci_print_unknown_param("position");
        return;
    }

    char* moves_pos = strstr(trimmed, "moves");
    char position_head[512];

    if (moves_pos) {
        size_t head_len = (size_t)(moves_pos - trimmed);
        if (head_len >= sizeof(position_head)) head_len = sizeof(position_head) - 1;
        strncpy(position_head, trimmed, head_len);
        position_head[head_len] = '\0';
    } else {
        strncpy(position_head, trimmed, sizeof(position_head) - 1);
        position_head[sizeof(position_head) - 1] = '\0';
    }

    if (strstr(position_head, "startpos")) {
        octopus_fen_parse(OCTOPUS_STARTPOS_FEN, &state->current_board, &state->current_state);
    } else if (strstr(position_head, "fen")) {
        char* fen_pos = strstr(position_head, "fen");
        if (fen_pos) {
            octopus_fen_parse(fen_pos + 4, &state->current_board, &state->current_state);
        }
    } else {
        octopus_uci_print_unknown_param(trimmed);
        return;
    }

    /* Process move list if present */
    if (moves_pos) {
        char* moves_list = moves_pos + 5;
        char* token_context = NULL;
        char* move_tok = strtok_r(moves_list, " \t\r\n", &token_context);

        while (move_tok != NULL) {
            if (strlen(move_tok) >= 4) {
                int from_f = move_tok[0] - 'a';
                int from_r = move_tok[1] - '1';
                int to_f   = move_tok[2] - 'a';
                int to_r   = move_tok[3] - '1';

                if (from_f >= 0 && from_f < 8 && from_r >= 0 && from_r < 8 &&
                    to_f >= 0 && to_f < 8 && to_r >= 0 && to_r < 8) {
                    square_t from_sq = (square_t)(from_r * 8 + from_f);
                    square_t to_sq   = (square_t)(to_r * 8 + to_f);

                    color_t side = (state->current_state.game_ply % 2 == 1) ? COLOR_BLACK : COLOR_WHITE;
                    bitboard_t from_mask = 1ULL << from_sq;
                    piece_type_t pc = PIECE_TYPE_NONE;

                    if (side == COLOR_WHITE) {
                        if (state->current_board.pawns_white & from_mask) pc = PIECE_TYPE_PAWN;
                        else if (state->current_board.knights_white & from_mask) pc = PIECE_TYPE_KNIGHT;
                        else if (state->current_board.bishops_white & from_mask) pc = PIECE_TYPE_BISHOP;
                        else if (state->current_board.rooks_white & from_mask) pc = PIECE_TYPE_ROOK;
                        else if (state->current_board.queens_white & from_mask) pc = PIECE_TYPE_QUEEN;
                        else if (state->current_board.king_white & from_mask) pc = PIECE_TYPE_KING;
                    } else {
                        if (state->current_board.pawns_black & from_mask) pc = PIECE_TYPE_PAWN;
                        else if (state->current_board.knights_black & from_mask) pc = PIECE_TYPE_KNIGHT;
                        else if (state->current_board.bishops_black & from_mask) pc = PIECE_TYPE_BISHOP;
                        else if (state->current_board.rooks_black & from_mask) pc = PIECE_TYPE_ROOK;
                        else if (state->current_board.queens_black & from_mask) pc = PIECE_TYPE_QUEEN;
                        else if (state->current_board.king_black & from_mask) pc = PIECE_TYPE_KING;
                    }

                    piece_type_t promo_pc = PIECE_TYPE_NONE;
                    if (move_tok[4] != '\0') {
                        switch (tolower((unsigned char)move_tok[4])) {
                            case 'n': promo_pc = PIECE_TYPE_KNIGHT; break;
                            case 'b': promo_pc = PIECE_TYPE_BISHOP; break;
                            case 'r': promo_pc = PIECE_TYPE_ROOK; break;
                            case 'q': promo_pc = PIECE_TYPE_QUEEN; break;
                            default: break;
                        }
                    }

                    if (pc != PIECE_TYPE_NONE) {
                        octopus_board_set_piece(&state->current_board, from_sq, PIECE_TYPE_NONE, side);
                        piece_type_t final_pc = (promo_pc != PIECE_TYPE_NONE) ? promo_pc : pc;
                        octopus_board_set_piece(&state->current_board, to_sq, final_pc, side);
                    }

                    state->current_state.game_ply++;
                    uint64_t zob = octopus_zobrist_calculate(&state->current_board, &state->current_state);
                    state->current_board.zobrist = zob;
                    state->current_state.zobrist = zob;
                }
            }
            move_tok = strtok_r(NULL, " \t\r\n", &token_context);
        }
    }
}
