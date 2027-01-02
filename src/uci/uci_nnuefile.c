/* =========================================================================
 * src/uci/uci_nnuefile.c - Layer 7: NNUE Weight Importer & Verifier Gateway
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#define _POSIX_C_SOURCE 200809L

#include "uci_nnuefile.h"
#include "uci.h"
#include "uci_options.h"
#include "bitboards.h"
#include "nnue.h"
#include "eval.h"
#include "chess.h"
#include "literals.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdatomic.h>

static atomic_int g_uci_nnue_pawn_value = OCTOPUS_DEFAULT_PAWN_VALUE;

int octopus_nnuefile_get_pawn_value(void) {
    return atomic_load(&g_uci_nnue_pawn_value);
}

static void octopus_nnuefile_calibrate_pawn_value(void) {
    static const char* const startpos_fen =
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

    static const char* const white_minus_pawn_fens[8] = {
        "rnbqkbnr/pppppppp/8/8/8/8/1PPPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppppppp/8/8/8/8/P1PPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppppppp/8/8/8/8/PP1PPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppppppp/8/8/8/8/PPP1PPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppppppp/8/8/8/8/PPPP1PPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPP1PP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPP1P/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPP1/RNBQKBNR w KQkq - 0 1"
    };

    static const char* const black_minus_pawn_fens[8] = {
        "rnbqkbnr/1ppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/p1pppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pp1ppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/ppp1pppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppp1ppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/ppppp1pp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppppp1p/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/ppppppp1/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
    };

    board_t brd;
    state_info_t st;
    if (!octopus_set_board_fen(startpos_fen, &brd, &st)) {
        atomic_store(&g_uci_nnue_pawn_value, OCTOPUS_DEFAULT_PAWN_VALUE);
        return;
    }

    int32_t base_score = (int32_t)octopssp_eval_position(&brd, &st);
    int32_t total = 0;

    for (int i = 0; i < 8; i++) {
        if (!octopus_set_board_fen(white_minus_pawn_fens[i], &brd, &st)) {
            atomic_store(&g_uci_nnue_pawn_value, OCTOPUS_DEFAULT_PAWN_VALUE);
            return;
        }
        int32_t s = (int32_t)octopssp_eval_position(&brd, &st);
        total += (base_score - s);
    }

    for (int i = 0; i < 8; i++) {
        if (!octopus_set_board_fen(black_minus_pawn_fens[i], &brd, &st)) {
            atomic_store(&g_uci_nnue_pawn_value, OCTOPUS_DEFAULT_PAWN_VALUE);
            return;
        }
        int32_t s = (int32_t)octopssp_eval_position(&brd, &st);
        total += (s - base_score);
    }

    if (total <= 0) {
        atomic_store(&g_uci_nnue_pawn_value, OCTOPUS_DEFAULT_PAWN_VALUE);
        return;
    }

    int calibrated = (int)((total + 8) / 16);
    if (calibrated < 100 || calibrated > 1000) {
        calibrated = OCTOPUS_DEFAULT_PAWN_VALUE;
    }
    atomic_store(&g_uci_nnue_pawn_value, calibrated);
}

static bool octopus_nnuefile_resolve_path(const char* input_path, char* resolved_buf, size_t buf_len) {
    if (!input_path || strlen(input_path) == 0) {
        return false;
    }

    /* 1. Direct path check (absolute or relative to current working directory) */
    FILE* f = fopen(input_path, "rb");
    if (f) {
        fclose(f);
        strncpy(resolved_buf, input_path, buf_len - 1);
        resolved_buf[buf_len - 1] = '\0';
        return true;
    }

    /* 2. Environment variable lookup (OCTOPUS_DATA_DIR) */
    if (input_path[0] != '/') {
        const char* data_dir = getenv("OCTOPUS_DATA_DIR");
        if (data_dir && strlen(data_dir) > 0) {
            size_t dir_len = strlen(data_dir);
            bool has_slash = (data_dir[dir_len - 1] == '/');
            snprintf(resolved_buf, buf_len, "%s%s%s", data_dir, has_slash ? "" : "/", input_path);

            f = fopen(resolved_buf, "rb");
            if (f) {
                fclose(f);
                return true;
            }
        }
    }

    return false;
}

bool octopus_nnuefile_load(const char* filepath, bool is_uci) {
    /* Guardrail 1: Check active search state before altering NNUE weight memory */
    uci_state_t* state = octopus_uci_get_state();
    if (state && state->is_searching) {
        if (is_uci) {
            literals_print_str(STR_UCI_ERROR_NNUE_SEARCH_ACTIVE);
        } else {
            literals_print_str(STR_CLI_ERROR_NNUE_SEARCH_ACTIVE);
        }
        return false;
    }

    /* Step 1: File path resolution */
    char resolved_path[1024];
    if (!octopus_nnuefile_resolve_path(filepath, resolved_path, sizeof(resolved_path))) {
        if (is_uci) {
            literals_print_str_fmt(STR_UCI_ERROR_NNUE_FILE_NOT_FOUND, filepath ? filepath : "");
        } else {
            literals_print_str_fmt(STR_CLI_ERROR_NNUE_FILE_NOT_FOUND, filepath ? filepath : "");
        }
        return false;
    }

    /* Step 2: Open and verify file size (HalfKAv2_NNUEWeights layout = 12.60 MB) */
    FILE* f = fopen(resolved_path, "rb");
    if (!f) {
        if (is_uci) {
            literals_print_str_fmt(STR_UCI_ERROR_NNUE_FILE_NOT_FOUND, resolved_path);
        } else {
            literals_print_str_fmt(STR_CLI_ERROR_NNUE_FILE_NOT_FOUND, resolved_path);
        }
        return false;
    }

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (fsize != (long)sizeof(HalfKAv2_NNUEWeights)) {
        fclose(f);
        if (is_uci) {
            literals_print_str_fmt(STR_UCI_ERROR_NNUE_FILE_SIZE, resolved_path, fsize, (long)sizeof(HalfKAv2_NNUEWeights));
        } else {
            literals_print_str_fmt(STR_CLI_ERROR_NNUE_FILE_SIZE, resolved_path, fsize, (long)sizeof(HalfKAv2_NNUEWeights));
        }
        return false;
    }

    /* Step 3: Allocate 64-byte aligned temporary candidate buffer */
    HalfKAv2_NNUEWeights* temp_weights = NULL;
    if (posix_memalign((void**)&temp_weights, 64, sizeof(HalfKAv2_NNUEWeights)) != 0 || !temp_weights) {
        fclose(f);
        return false;
    }

    size_t bytes_read = fread(temp_weights, 1, sizeof(HalfKAv2_NNUEWeights), f);
    fclose(f);

    if (bytes_read != sizeof(HalfKAv2_NNUEWeights)) {
        free(temp_weights);
        return false;
    }

    /* Step 4: Area A verification (structural layout & non-zero density) */
    size_t total_ft_elems = NNUE_FEATURE_SIZE * NNUE_ACCUMULATOR_SIZE;
    size_t non_zero_count = 0;
    for (size_t i = 0; i < total_ft_elems; ++i) {
        if (temp_weights->ft_weights[i] != 0) {
            non_zero_count++;
        }
    }
    double non_zero_ratio = (double)non_zero_count / (double)total_ft_elems;
    if (non_zero_ratio < 0.10) {
        free(temp_weights);
        if (is_uci) {
            literals_print_str_fmt(STR_UCI_ERROR_NNUE_VERIFY_DENSITY, resolved_path, non_zero_ratio * 100.0);
        } else {
            literals_print_str_fmt(STR_CLI_ERROR_NNUE_VERIFY_DENSITY, resolved_path, non_zero_ratio * 100.0);
        }
        return false;
    }

    /* Step 5: Transactional Memory Swap & Layer 5b Area B accuracy verification */
    HalfKAv2_NNUEWeights* backup_weights = NULL;
    if (posix_memalign((void**)&backup_weights, 64, sizeof(HalfKAv2_NNUEWeights)) != 0 || !backup_weights) {
        free(temp_weights);
        return false;
    }

    /* Back up active main weights and set candidate weights in g_nnue_weights */
    memcpy(backup_weights, &g_nnue_weights, sizeof(HalfKAv2_NNUEWeights));
    octopssp_nnue_set_weights(temp_weights);

    bool area_b_passed = octopssp_eval_verify_accuracy();

    if (area_b_passed) {
        /* Success: Candidate weights remain active in g_nnue_weights */
        octopus_nnuefile_calibrate_pawn_value();
        free(temp_weights);
        free(backup_weights);
        return true;
    } else {
        /* Failure: Roll back to original backup weight set */
        octopssp_nnue_set_weights(backup_weights);
        free(temp_weights);
        free(backup_weights);
        if (is_uci) {
            literals_print_str_fmt(STR_UCI_ERROR_NNUE_VERIFY_FAIL, resolved_path);
        } else {
            literals_print_str_fmt(STR_CLI_ERROR_NNUE_VERIFY_FAIL, resolved_path);
        }
        return false;
    }
}

bool octopus_nnuefile_init_startup(const char* cli_weights_path) {
    /* Initialize spatial factorizer tables and default synthesized baseline weights in Layer 5 */
    octopssp_eval_init();
    octopus_nnuefile_calibrate_pawn_value();

    if (cli_weights_path && strlen(cli_weights_path) > 0) {
        return octopus_nnuefile_load(cli_weights_path, false);
    }

    /* Look for default octopus.nnue in CWD or $OCTOPUS_DATA_DIR */
    char default_path[1024];
    if (octopus_nnuefile_resolve_path("octopus.nnue", default_path, sizeof(default_path))) {
        bool loaded = octopus_nnuefile_load("octopus.nnue", false);
        if (loaded) {
            return true;
        }
        return false;
    }

    return true;
}
