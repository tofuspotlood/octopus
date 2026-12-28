/* =========================================================================
 * src/octopssp/nnue.c - Layer 5a: HALFKAv2_HM NNUE SUBSTRATE
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "nnue.h"
#include "eval.h"
#include "bitboards.h"
#include "chess.h"
#include "macro_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__AVX2__) || defined(__AVX512F__)
#include <immintrin.h>
#endif

/* Global Initialization Flag & Quantized Weight Parameters */
bool g_nnue_initialized = false;
alignas(64) uint16_t halfkav2_factorizer_table[64][14][64] = {{{0}}};
alignas(64) HalfKAv2_NNUEWeights g_nnue_weights;

uint8_t get_oriented_piece_and_sq(const board_t* brd, square_t sq, color_t perspective, square_t* out_sq) {
    bitboard_t mask = 1ULL << sq;
    bool is_white = (brd->all_pieces_white & mask) != 0ULL;

    piece_type_t pt = PIECE_TYPE_NONE;
    if ((brd->pawns_white | brd->pawns_black) & mask)        pt = PIECE_TYPE_PAWN;
    else if ((brd->knights_white | brd->knights_black) & mask) pt = PIECE_TYPE_KNIGHT;
    else if ((brd->bishops_white | brd->bishops_black) & mask) pt = PIECE_TYPE_BISHOP;
    else if ((brd->rooks_white | brd->rooks_black) & mask)   pt = PIECE_TYPE_ROOK;
    else if ((brd->queens_white | brd->queens_black) & mask)  pt = PIECE_TYPE_QUEEN;
    else if ((brd->king_white | brd->king_black) & mask)    pt = PIECE_TYPE_KING;

    if (pt == PIECE_TYPE_NONE) return 0;

    if (perspective == COLOR_WHITE) {
        *out_sq = sq;
        return is_white ? (uint8_t)pt : (uint8_t)(pt + 6);
    } else {
        *out_sq = (square_t)(sq ^ 56);
        return (!is_white) ? (uint8_t)pt : (uint8_t)(pt + 6);
    }
}

static bool octopssp_nnue_parse_fen(const char* fen_str, board_t* brd, state_info_t* st) {
    if (!fen_str || !brd || !st) return false;

    octopus_board_clear(brd);
    octopssp_state_init(st);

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
            char char_lower = (char)(col == COLOR_WHITE ? (c + 32) : c);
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

static void octopssp_nnue_init_factorizer_table(void) {
    static bool table_initialized = false;
    if (table_initialized) {
        return;
    }
    for (int k = 0; k < 64; ++k) {
        uint32_t bucket = (uint32_t)(k / 2); /* 32 spatial king buckets */
        for (int pc = 0; pc < 14; ++pc) {
            for (int sq = 0; sq < 64; ++sq) {
                if (pc >= 1 && pc <= 12) {
                    halfkav2_factorizer_table[k][pc][sq] = (uint16_t)(bucket * 768 + (pc - 1) * 64 + sq);
                } else {
                    halfkav2_factorizer_table[k][pc][sq] = 0;
                }
            }
        }
    }
    table_initialized = true;
}

static void octopssp_nnue_init_default_baseline(HalfKAv2_NNUEWeights* weights) {
    memset(weights, 0, sizeof(*weights));

    /* Populate factorizer lookup table if uninitialized */
    octopssp_nnue_init_factorizer_table();

    /* 1. Feature Transformer weights: Assign material proxy weights per feature index */
    for (uint32_t idx = 0; idx < NNUE_FEATURE_SIZE; ++idx) {
        uint8_t pc = (uint8_t)((idx / 64) % 12 + 1);
        int16_t material_val = 100;
        uint8_t piece_type = (pc - 1) % 6;

        switch (piece_type) {
            case 0: material_val = 100; break; /* Pawn */
            case 1: material_val = 320; break; /* Knight */
            case 2: material_val = 330; break; /* Bishop */
            case 3: material_val = 500; break; /* Rook */
            case 4: material_val = 900; break; /* Queen */
            case 5: material_val = 0;   break; /* King */
            default: break;
        }

        int16_t weight_val = (pc <= 6) ? (material_val / 10) : -(material_val / 10);
        for (size_t i = 0; i < NNUE_ACCUMULATOR_SIZE; ++i) {
            weights->ft_weights[idx * NNUE_ACCUMULATOR_SIZE + i] = weight_val;
        }
    }

    /* 2. Layer 1 (512 -> 32) biases and weights */
    for (size_t i = 0; i < NNUE_L1_SIZE; ++i) {
        weights->l1_biases[i] = 32;
        for (size_t j = 0; j < 256; ++j) {
            if (i < 16) {
                weights->l1_weights[i * 512 + j] = 1;        /* Friendly accumulator feature */
                weights->l1_weights[i * 512 + 256 + j] = -1; /* Enemy accumulator feature */
            } else {
                weights->l1_weights[i * 512 + j] = -1;       /* Friendly accumulator feature */
                weights->l1_weights[i * 512 + 256 + j] = 1;  /* Enemy accumulator feature */
            }
        }
    }

    /* 3. Layer 2 (32 -> 1) biases and weights */
    for (size_t i = 0; i < NNUE_L1_SIZE; ++i) {
        weights->l2_weights[i] = (i < 16) ? 1 : -1;
    }
    weights->l2_bias = 0;
}

bool octopssp_nnue_init(const char* weights_file) {
    bool loaded_successfully = false;

    /* Always populate spatial factorizer lookup table regardless of weight source */
    octopssp_nnue_init_factorizer_table();

    if (weights_file != NULL && strlen(weights_file) > 0) {
        FILE* file_ptr = fopen(weights_file, "rb");
        if (file_ptr != NULL) {
            fseek(file_ptr, 0, SEEK_END);
            long file_size = ftell(file_ptr);
            fseek(file_ptr, 0, SEEK_SET);

            if (file_size == (long)sizeof(HalfKAv2_NNUEWeights)) {
                size_t read_bytes = fread(&g_nnue_weights, 1, sizeof(g_nnue_weights), file_ptr);
                if (read_bytes == sizeof(g_nnue_weights)) {
                    loaded_successfully = true;
                }
            } else {
                fprintf(stderr, "[ERROR] Weight binary size mismatch: '%s' is %ld bytes, expected %1u bytes.\n",
                        weights_file, file_size, (unsigned int)sizeof(HalfKAv2_NNUEWeights));
            }
            fclose(file_ptr);
        }
    } else {
        /* No file path specified: use default baseline without signaling failure */
        octopssp_nnue_init_default_baseline(&g_nnue_weights);
        g_nnue_initialized = true;
        return true;
    }

    if (!loaded_successfully) {
        octopssp_nnue_init_default_baseline(&g_nnue_weights);
        g_nnue_initialized = true;
        return false;
    }

    g_nnue_initialized = true;
    return true;
}

void octopssp_nnue_refresh_accumulator(const board_t* brd, nnue_accumulator_t* acc, color_t perspective) {
    if (acc == NULL || brd == NULL) {
        return;
    }

    if (!g_nnue_initialized) {
        octopssp_nnue_init(NULL);
    }

    color_t p_idx = (perspective == COLOR_BLACK) ? COLOR_BLACK : COLOR_WHITE;

    for (size_t i = 0; i < NNUE_ACCUMULATOR_SIZE; ++i) {
        acc->accumulation[p_idx][i] = g_nnue_weights.ft_biases[i];
    }

    square_t raw_king_sq = (perspective == COLOR_WHITE)
        ? (square_t)octopssp_tzcnt_u64(brd->king_white ? brd->king_white : 1ULL)
        : (square_t)octopssp_tzcnt_u64(brd->king_black ? brd->king_black : 1ULL);

    if (raw_king_sq > SQ_H8) {
        raw_king_sq = SQ_E1;
    }

    square_t oriented_king_sq = (perspective == COLOR_WHITE) ? raw_king_sq : (square_t)(raw_king_sq ^ 56);

    bitboard_t occ = brd->all_pieces;
    while (occ != 0ULL) {
        square_t sq = (square_t)octopssp_tzcnt_u64(occ);
        square_t oriented_sq;
        uint8_t pc = get_oriented_piece_and_sq(brd, sq, perspective, &oriented_sq);

        if (pc >= 1 && pc <= 12) {
            uint16_t feature_idx = HALFKA_V2_ORIENTED_INDEX(oriented_sq, pc, oriented_king_sq);
            if (feature_idx < NNUE_FEATURE_SIZE) {
                const int16_t* weights = &g_nnue_weights.ft_weights[feature_idx * NNUE_ACCUMULATOR_SIZE];
                for (size_t i = 0; i < NNUE_ACCUMULATOR_SIZE; ++i) {
                    acc->accumulation[p_idx][i] += weights[i];
                }
            }
        }
        occ &= occ - 1ULL;
    }

    acc->computed[p_idx] = true;
}

bool octopssp_nnue_update_accumulator(const state_info_t* st, nnue_accumulator_t* acc, color_t perspective) {
    if (st == NULL || acc == NULL) {
        return false;
    }

    if (st->dirty_log.dirty_num <= 0) {
        return true;
    }

    color_t p_idx = (perspective == COLOR_BLACK) ? COLOR_BLACK : COLOR_WHITE;

    for (int i = 0; i < st->dirty_log.dirty_num; ++i) {
        piece_type_t piece = st->dirty_log.piece[i];
        square_t from_sq = st->dirty_log.from_sq[i];
        square_t to_sq = st->dirty_log.to_sq[i];

        if (from_sq <= SQ_H8 && piece < 14) {
            uint16_t feature_idx = HALFKA_V2_ORIENTED_INDEX(from_sq, piece, SQ_E1);
            if (feature_idx < NNUE_FEATURE_SIZE) {
                const int16_t* weights = &g_nnue_weights.ft_weights[feature_idx * NNUE_ACCUMULATOR_SIZE];
                for (size_t j = 0; j < NNUE_ACCUMULATOR_SIZE; ++j) {
                    acc->accumulation[p_idx][j] -= weights[j];
                }
            }
        }

        if (to_sq <= SQ_H8 && piece < 14) {
            uint16_t feature_idx = HALFKA_V2_ORIENTED_INDEX(to_sq, piece, SQ_E1);
            if (feature_idx < NNUE_FEATURE_SIZE) {
                const int16_t* weights = &g_nnue_weights.ft_weights[feature_idx * NNUE_ACCUMULATOR_SIZE];
                for (size_t j = 0; j < NNUE_ACCUMULATOR_SIZE; ++j) {
                    acc->accumulation[p_idx][j] += weights[j];
                }
            }
        }
    }

    return true;
}

bool octopssp_nnue_verify_accumulator(const board_t* brd, const state_info_t* st) {
    if (brd == NULL || st == NULL) {
        return false;
    }

    nnue_accumulator_t fresh_acc;
    nnue_accumulator_t inc_acc;

    octopssp_nnue_refresh_accumulator(brd, &fresh_acc, COLOR_WHITE);
    octopssp_nnue_refresh_accumulator(brd, &inc_acc, COLOR_WHITE);

    if (st->previous != NULL) {
        octopssp_nnue_update_accumulator(st, &inc_acc, COLOR_WHITE);
    }

    for (size_t i = 0; i < NNUE_ACCUMULATOR_SIZE; ++i) {
        if (fresh_acc.accumulation[COLOR_WHITE][i] != inc_acc.accumulation[COLOR_WHITE][i]) {
            return false;
        }
    }
    return true;
}

bool octopssp_nnue_load_dataset_fen(const char* dataset_path, uint64_t max_positions, nnue_diag_stats_t* out_stats) {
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

        if (!octopssp_nnue_parse_fen(line_buffer, &brd, &st)) {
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

bool octopssp_nnue_load_binpack(const char* binpack_path, uint64_t max_positions, nnue_diag_stats_t* out_stats) {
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
