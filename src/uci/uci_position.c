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
#include "zobrist.h"
#include "eval.h"
#include "nnue.h"
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

uint64_t octopus_zobrist_calculate(const board_t* brd, const state_info_t* st) {
    if (!brd || !st) return 0ULL;

    octopssp_zobrist_init();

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

bool octopus_fen_parse(const char* fen_str, board_t* brd, state_info_t* st) {
    if (!fen_str || !brd || !st) return false;

    /* 1. Delegate board piece placement parsing & king presence verification to Layer 2 */
    if (!octopus_chess_parse_fen(fen_str, brd)) {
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


bool octopus_load_dataset_fen(const char* dataset_path, uint64_t max_positions, nnue_diag_stats_t* out_stats) {
    if (dataset_path == NULL || out_stats == NULL) {
        return false;
    }

    FILE* file_ptr = fopen(dataset_path, "r");
    if (file_ptr == NULL) {
        return false;
    }

    memset(out_stats, 0, sizeof(*out_stats));
    out_stats->min_score = 32767;
    out_stats->max_score = -32768;

    char line_buffer[256];
    uint64_t count = 0;
    clock_t start_ticks = clock();

    board_t brd;
    state_info_t st;

    while (fgets(line_buffer, sizeof(line_buffer), file_ptr) != NULL) {
        if (max_positions > 0 && count >= max_positions) {
            break;
        }

        if (line_buffer[0] == '\0' || line_buffer[0] == '#' || line_buffer[0] == '\n' || line_buffer[0] == '\r') {
            continue;
        }

        if (!octopus_chess_parse_fen(line_buffer, &brd)) {
            continue;
        }

        octopssp_state_init(&st);

        int16_t score = octopssp_eval_position(&brd, &st);
        bool parity_pass = octopssp_nnue_verify_accumulator(&brd, &st);

        count++;
        out_stats->positions_evaluated++;
        if (parity_pass) {
            out_stats->parity_verifications_passed++;
        } else {
            out_stats->parity_verifications_failed++;
        }

        if (score < out_stats->min_score) out_stats->min_score = score;
        if (score > out_stats->max_score) out_stats->max_score = score;
        out_stats->total_score_sum += score;
    }

    fclose(file_ptr);

    if (count == 0) {
        return false;
    }

    clock_t end_ticks = clock();
    double elapsed_sec = (double)(end_ticks - start_ticks) / CLOCKS_PER_SEC;
    out_stats->elapsed_sec = (elapsed_sec < 0.000001) ? 0.000001 : elapsed_sec;

    return (out_stats->parity_verifications_failed == 0);
}

bool octopus_load_binpack(const char* binpack_path, uint64_t max_positions, nnue_diag_stats_t* out_stats) {
    if (binpack_path == NULL || out_stats == NULL) {
        return false;
    }

    FILE* file_ptr = fopen(binpack_path, "rb");
    if (file_ptr == NULL) {
        return false;
    }

    memset(out_stats, 0, sizeof(*out_stats));
    out_stats->min_score = 32767;
    out_stats->max_score = -32768;

    uint64_t count = 0;
    clock_t start_ticks = clock();

    board_t brd;
    state_info_t st;
    uint8_t chunk[32];

    while (fread(chunk, 1, 32, file_ptr) == 32) {
        if (max_positions > 0 && count >= max_positions) {
            break;
        }

        uint8_t w_king = chunk[0];
        uint8_t b_king = chunk[1];
        uint8_t stm = chunk[2];

        if (w_king >= 64 || b_king >= 64) {
            continue;
        }

        octopus_board_clear(&brd);
        octopssp_state_init(&st);

        octopus_board_set_piece(&brd, (square_t)w_king, PIECE_TYPE_KING, COLOR_WHITE);
        octopus_board_set_piece(&brd, (square_t)b_king, PIECE_TYPE_KING, COLOR_BLACK);

        for (int b_idx = 8; b_idx < 24; ++b_idx) {
            uint8_t byte_val = chunk[b_idx];
            if (byte_val == 0xFF) continue;

            square_t sq = (square_t)((b_idx - 8) * 4 + (byte_val % 4));
            uint8_t pc = (byte_val >> 4) % 12;

            if (sq < 64 && sq != (square_t)w_king && sq != (square_t)b_king) {
                color_t col = (pc < 6) ? COLOR_WHITE : COLOR_BLACK;
                uint8_t raw_type = pc % 6;
                piece_type_t pt = PIECE_TYPE_NONE;
                switch (raw_type) {
                    case 0: pt = PIECE_TYPE_PAWN; break;
                    case 1: pt = PIECE_TYPE_KNIGHT; break;
                    case 2: pt = PIECE_TYPE_BISHOP; break;
                    case 3: pt = PIECE_TYPE_ROOK; break;
                    case 4: pt = PIECE_TYPE_QUEEN; break;
                    case 5: pt = PIECE_TYPE_KING; break;
                    default: break;
                }
                if (pt != PIECE_TYPE_NONE && pt != PIECE_TYPE_KING) {
                    octopus_board_set_piece(&brd, sq, pt, col);
                }
            }
        }

        color_t side_to_move = (stm == 0) ? COLOR_WHITE : COLOR_BLACK;
        int16_t score = octopssp_eval_position_side(&brd, &st, side_to_move);
        bool parity_pass = octopssp_nnue_verify_accumulator(&brd, &st);

        count++;
        out_stats->positions_evaluated++;
        if (parity_pass) {
            out_stats->parity_verifications_passed++;
        } else {
            out_stats->parity_verifications_failed++;
        }

        if (score < out_stats->min_score) out_stats->min_score = score;
        if (score > out_stats->max_score) out_stats->max_score = score;
        out_stats->total_score_sum += score;
    }

    fclose(file_ptr);

    if (count == 0) {
        return false;
    }

    clock_t end_ticks = clock();
    double elapsed_sec = (double)(end_ticks - start_ticks) / CLOCKS_PER_SEC;
    out_stats->elapsed_sec = (elapsed_sec < 0.000001) ? 0.000001 : elapsed_sec;

    return (out_stats->parity_verifications_failed == 0);
}
