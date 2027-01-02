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
#include "moves.h"
#include "eval.h"
#include "nnue.h"
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

void octopus_uci_cmd_position(const char* args_str) {
    if (!args_str) return;

    uci_state_t* state = octopus_uci_get_state();
    if (!state) return;

    /* Make writable local copy of args_str to guarantee const-safety */
    char args_copy[OCTOPUS_UCI_CMD_BUFFER_SIZE];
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
        octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &state->current_board, &state->current_state);
        state->active_color = COLOR_WHITE;
    } else if (strstr(position_head, "fen")) {
        char* fen_pos = strstr(position_head, "fen");
        if (fen_pos) {
            octopus_set_board_fen(fen_pos + 4, &state->current_board, &state->current_state);
            state->active_color = (state->current_state.game_ply % 2 == 1) ? COLOR_BLACK : COLOR_WHITE;
        }
    } else {
        octopus_uci_print_unknown_param(trimmed);
        return;
    }

    /* Seed root history stack frame */
    uint32_t hist_idx = 0;
    state->game_ply = 0;
    state->history_stack[0] = state->current_state;
    state->history_stack[0].previous = NULL;

    /* Replay move list through Layer 4 make_move to preserve castling, EP, halfmove clock, and history */
    if (moves_pos) {
        char* moves_list = moves_pos + 5;
        char* token_context = NULL;
        char* move_tok = strtok_r(moves_list, " \t\r\n", &token_context);

        while (move_tok != NULL && (hist_idx + 1U) < MAX_MOVES_PER_GAME) {
            if (strlen(move_tok) >= 4) {
                int from_f = move_tok[0] - 'a';
                int from_r = move_tok[1] - '1';
                int to_f   = move_tok[2] - 'a';
                int to_r   = move_tok[3] - '1';

                if (from_f >= 0 && from_f < 8 && from_r >= 0 && from_r < 8 &&
                    to_f >= 0 && to_f < 8 && to_r >= 0 && to_r < 8) {
                    square_t from_sq = (square_t)(from_r * 8 + from_f);
                    square_t to_sq   = (square_t)(to_r * 8 + to_f);

                    color_t side = state->active_color;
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

                    if (pc != PIECE_TYPE_NONE) {
                        uint8_t flags = FLAG_NORMAL;

                        if (move_tok[4] != '\0') {
                            switch (tolower((unsigned char)move_tok[4])) {
                                case 'n': flags = FLAG_PROMOTION_KNIGHT; break;
                                case 'b': flags = FLAG_PROMOTION_BISHOP; break;
                                case 'r': flags = FLAG_PROMOTION_ROOK; break;
                                case 'q': flags = FLAG_PROMOTION_QUEEN; break;
                                default: break;
                            }
                        } else if (pc == PIECE_TYPE_KING) {
                            int file_diff = to_f - from_f;
                            if (file_diff == 2) {
                                flags = FLAG_CASTLE_SHORT;
                            } else if (file_diff == -2) {
                                flags = FLAG_CASTLE_LONG;
                            }
                        } else if (pc == PIECE_TYPE_PAWN && to_sq == state->history_stack[hist_idx].en_passant_sq) {
                            flags = FLAG_EN_PASSANT;
                        }

                        uint16_t move = PACK_MOVE(from_sq, to_sq, flags);
                        state_info_t* prev_st = &state->history_stack[hist_idx];
                        state_info_t* next_st = &state->history_stack[hist_idx + 1U];
                        octopssp_state_init(next_st);

                        if (side == COLOR_WHITE) {
                            octopssp_make_move_white(&state->current_board, move, next_st, prev_st);
                        } else {
                            octopssp_make_move_black(&state->current_board, move, next_st, prev_st);
                        }

                        hist_idx++;
                        state->game_ply++;
                        state->active_color = (side == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;
                    }
                }
            }
            move_tok = strtok_r(NULL, " \t\r\n", &token_context);
        }

        if (hist_idx > 0) {
            state->current_state = state->history_stack[hist_idx];
            state->current_board.zobrist = state->current_state.zobrist;
            octopus_board_update_attacks(&state->current_board, COLOR_WHITE);
            octopus_board_update_attacks(&state->current_board, COLOR_BLACK);
            octopus_board_update_pins(&state->current_board, state->active_color);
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

        if (!octopus_set_board_fen(line_buffer, &brd, &st)) {
            continue;
        }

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
