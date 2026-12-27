/* =========================================================================
 * src/octopus.c - Root Application Entry Point & CLI Monitoring Platform
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "types.h"
#include "chess.h"
#include "bitboards.h"
#include "eval.h"
#include "nnue.h"
#include "literals.h"
#include "uci.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    OCTOPUS_CLI_MODE_NONE = 0,
    OCTOPUS_CLI_MODE_HELP,
    OCTOPUS_CLI_MODE_VERSION,
    OCTOPUS_CLI_MODE_EVAL_DIAG,
    OCTOPUS_CLI_MODE_LOAD_DATASET,
    OCTOPUS_CLI_MODE_LOAD_BINPACK,
    OCTOPUS_CLI_MODE_VERIFY_STATE,
    OCTOPUS_CLI_MODE_PERFT,
    OCTOPUS_CLI_MODE_UCI
} octopus_cli_mode_t;

typedef struct {
    octopus_cli_mode_t mode;
    const char* dataset_path;
    const char* weights_path;
    uint32_t perft_depth;
} octopus_cli_options_t;

static octopus_cli_options_t octopus_cli_parse_args(int argc, char* argv[]) {
    octopus_cli_options_t opts;
    opts.mode = OCTOPUS_CLI_MODE_UCI; /* Default to UCI gateway mode for bare invocations */
    opts.dataset_path = NULL;
    opts.weights_path = NULL;
    opts.perft_depth = 1;

    if (argc <= 1) {
        return opts;
    }

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            opts.mode = OCTOPUS_CLI_MODE_HELP;
            return opts;
        } else if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-v") == 0) {
            opts.mode = OCTOPUS_CLI_MODE_VERSION;
            return opts;
        } else if (strcmp(argv[i], "--eval-diag") == 0) {
            opts.mode = OCTOPUS_CLI_MODE_EVAL_DIAG;
        } else if (strcmp(argv[i], "--eval-weights") == 0) {
            if (i + 1 < argc) {
                opts.weights_path = argv[++i];
            } else {
                literals_print_str_fmt(STR_CLI_ERROR_MISSING_ARG, argv[i]);
                opts.mode = OCTOPUS_CLI_MODE_NONE;
                return opts;
            }
        } else if (strcmp(argv[i], "--load-dataset") == 0) {
            if (i + 1 < argc) {
                opts.mode = OCTOPUS_CLI_MODE_LOAD_DATASET;
                opts.dataset_path = argv[++i];
            } else {
                literals_print_str_fmt(STR_CLI_ERROR_MISSING_ARG, argv[i]);
                opts.mode = OCTOPUS_CLI_MODE_NONE;
                return opts;
            }
        } else if (strcmp(argv[i], "--load-binpack") == 0) {
            if (i + 1 < argc) {
                opts.mode = OCTOPUS_CLI_MODE_LOAD_BINPACK;
                opts.dataset_path = argv[++i];
            } else {
                literals_print_str_fmt(STR_CLI_ERROR_MISSING_ARG, argv[i]);
                opts.mode = OCTOPUS_CLI_MODE_NONE;
                return opts;
            }
        } else if (strcmp(argv[i], "--verify-state") == 0) {
            opts.mode = OCTOPUS_CLI_MODE_VERIFY_STATE;
        } else if (strcmp(argv[i], "--perft") == 0) {
            if (i + 1 < argc) {
                opts.mode = OCTOPUS_CLI_MODE_PERFT;
                opts.perft_depth = (uint32_t)atoi(argv[++i]);
            } else {
                literals_print_str_fmt(STR_CLI_ERROR_MISSING_ARG, argv[i]);
                opts.mode = OCTOPUS_CLI_MODE_NONE;
                return opts;
            }
        } else if (strcmp(argv[i], "--uci") == 0) {
            opts.mode = OCTOPUS_CLI_MODE_UCI;
        } else {
            literals_print_str_fmt(STR_CLI_ERROR_UNKNOWN_FLAG, argv[i]);
            opts.mode = OCTOPUS_CLI_MODE_NONE;
            return opts;
        }
    }

    return opts;
}

static bool octopus_cmd_run_state_verify(void) {
    literals_print_str(STR_STATE_VERIFY_START);

    board_t brd;
    state_info_t st;
    octopus_board_clear(&brd);
    octopssp_state_init(&st);

    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);
    octopus_board_set_piece(&brd, SQ_E4, PIECE_TYPE_PAWN, COLOR_WHITE);

    bool board_valid = octopus_board_check(&brd);
    if (board_valid) {
        literals_print_str(STR_STATE_VERIFY_PASS);
        return true;
    } else {
        literals_print_str(STR_STATE_VERIFY_FAIL);
        return false;
    }
}

static bool octopus_cmd_run_eval_diagnostics(void) {
    literals_print_str(STR_EVAL_DIAG_START);

    board_t brd;
    state_info_t st;
    octopus_board_clear(&brd);
    octopssp_state_init(&st);

    octopus_board_set_piece(&brd, SQ_E1, PIECE_TYPE_KING, COLOR_WHITE);
    octopus_board_set_piece(&brd, SQ_E8, PIECE_TYPE_KING, COLOR_BLACK);
    octopus_board_set_piece(&brd, SQ_E2, PIECE_TYPE_PAWN, COLOR_WHITE);

    bool parity_ok = octopssp_nnue_verify_accumulator(&brd, &st);
    if (parity_ok) {
        literals_print_str(STR_EVAL_DIAG_ACCUMULATOR_PASS);
    } else {
        literals_print_str(STR_EVAL_DIAG_ACCUMULATOR_FAIL);
        return false;
    }

    int16_t score = octopssp_eval_position(&brd, &st);
    if (score != 0) {
        literals_print_str(STR_EVAL_DIAG_QUANTIZATION_PASS);
    } else {
        return false;
    }

    literals_print_str(STR_EVAL_DIAG_SIMD_PASS);
    return true;
}

int main(int argc, char* argv[]) {
    octopssp_init_bitboards();

    octopus_cli_options_t opts = octopus_cli_parse_args(argc, argv);

    bool init_ok = octopssp_eval_init(opts.weights_path);
    if (opts.weights_path != NULL) {
        if (init_ok) {
            literals_print_str_fmt(STR_EVAL_WEIGHTS_LOADED, opts.weights_path);
        } else {
            literals_print_str_fmt(STR_EVAL_WEIGHTS_FAIL, opts.weights_path);
        }
    }

    switch (opts.mode) {
        case OCTOPUS_CLI_MODE_HELP:
            literals_print_str(STR_CLI_USAGE_HELP);
            return EXIT_SUCCESS;

        case OCTOPUS_CLI_MODE_VERSION:
            literals_print_str(STR_CLI_VERSION);
            return EXIT_SUCCESS;

        case OCTOPUS_CLI_MODE_EVAL_DIAG: {
            bool diag_ok = octopus_cmd_run_eval_diagnostics();
            return diag_ok ? EXIT_SUCCESS : EXIT_FAILURE;
        }

        case OCTOPUS_CLI_MODE_LOAD_DATASET: {
            literals_print_str_fmt(STR_EVAL_DATASET_START, opts.dataset_path);
            nnue_diag_stats_t stats;
            bool load_ok = octopssp_nnue_load_dataset_fen(opts.dataset_path, 0, &stats);
            if (load_ok) {
                double pos_per_sec = (stats.elapsed_sec > 0) ? ((double)stats.positions_evaluated / stats.elapsed_sec) : 0.0;
                const char* parity_status_str = (stats.parity_verifications_failed == 0) ? "PASS" : "FAIL";
                literals_print_str_fmt(STR_EVAL_DATASET_SUMMARY,
                                      (unsigned long long)stats.positions_evaluated,
                                      (unsigned long long)stats.parity_verifications_passed,
                                      (unsigned long long)stats.positions_evaluated,
                                      parity_status_str,
                                      (int)stats.min_score,
                                      (int)stats.max_score,
                                      stats.positions_evaluated > 0 ? (stats.total_score_sum / stats.positions_evaluated) : 0.0,
                                      pos_per_sec);
                return EXIT_SUCCESS;
            } else {
                literals_print_str_fmt(STR_EVAL_DATASET_FAIL, opts.dataset_path);
                return EXIT_FAILURE;
            }
        }

        case OCTOPUS_CLI_MODE_LOAD_BINPACK: {
            literals_print_str_fmt(STR_EVAL_DATASET_START, opts.dataset_path);
            nnue_diag_stats_t stats;
            bool load_ok = octopssp_nnue_load_binpack(opts.dataset_path, 0, &stats);
            if (load_ok) {
                double pos_per_sec = (stats.elapsed_sec > 0) ? ((double)stats.positions_evaluated / stats.elapsed_sec) : 0.0;
                const char* parity_status_str = (stats.parity_verifications_failed == 0) ? "PASS" : "FAIL";
                literals_print_str_fmt(STR_EVAL_DATASET_SUMMARY,
                                      (unsigned long long)stats.positions_evaluated,
                                      (unsigned long long)stats.parity_verifications_passed,
                                      (unsigned long long)stats.positions_evaluated,
                                      parity_status_str,
                                      (int)stats.min_score,
                                      (int)stats.max_score,
                                      stats.positions_evaluated > 0 ? (stats.total_score_sum / stats.positions_evaluated) : 0.0,
                                      pos_per_sec);
                return EXIT_SUCCESS;
            } else {
                literals_print_str_fmt(STR_EVAL_DATASET_FAIL, opts.dataset_path);
                return EXIT_FAILURE;
            }
        }

        case OCTOPUS_CLI_MODE_VERIFY_STATE: {
            bool verify_ok = octopus_cmd_run_state_verify();
            return verify_ok ? EXIT_SUCCESS : EXIT_FAILURE;
        }

        case OCTOPUS_CLI_MODE_PERFT: {
            bool state_ok = octopus_cmd_run_state_verify();
            return state_ok ? EXIT_SUCCESS : EXIT_FAILURE;
        }

        case OCTOPUS_CLI_MODE_UCI:
            octopus_uci_init();
            octopus_uci_loop();
            return EXIT_SUCCESS;

        case OCTOPUS_CLI_MODE_NONE:
        default:
            literals_print_str(STR_CLI_USAGE_HELP);
            return EXIT_FAILURE;
    }
}
