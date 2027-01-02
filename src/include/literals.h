/* =========================================================================
 * src/literals.h - Centralized String & Localization Literals Catalog
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_LITERALS_H
#define OCTOPUS_LITERALS_H

#include <stdarg.h>
#include <stdbool.h>

#ifndef OCTOPUS_BUILD_TAG
#define OCTOPUS_BUILD_TAG "dist-b0-0000.000"
#endif

typedef enum {
    /* CLI Framework & Initialization Strings */
    STR_CLI_USAGE_HELP = 0,
    STR_CLI_VERSION,
    STR_CLI_ERROR_UNKNOWN_FLAG,
    STR_CLI_ERROR_MISSING_ARG,

    /* NNUE Layer 5 Diagnostic Strings */
    STR_EVAL_DIAG_START,
    STR_EVAL_DIAG_ACCUMULATOR_PASS,
    STR_EVAL_DIAG_ACCUMULATOR_FAIL,
    STR_EVAL_DIAG_SIMD_PASS,
    STR_EVAL_DIAG_QUANTIZATION_PASS,
    STR_EVAL_WEIGHTS_LOADED,
    STR_EVAL_WEIGHTS_FAIL,
    STR_EVAL_DATASET_START,
    STR_EVAL_DATASET_SUMMARY,
    STR_EVAL_DATASET_FAIL,

    /* NNUE Weight Loading & Verification Gateway Strings */
    STR_UCI_ERROR_NNUE_SEARCH_ACTIVE,
    STR_CLI_ERROR_NNUE_SEARCH_ACTIVE,
    STR_UCI_ERROR_NNUE_FILE_NOT_FOUND,
    STR_CLI_ERROR_NNUE_FILE_NOT_FOUND,
    STR_UCI_ERROR_NNUE_FILE_SIZE,
    STR_CLI_ERROR_NNUE_FILE_SIZE,
    STR_UCI_ERROR_NNUE_VERIFY_DENSITY,
    STR_CLI_ERROR_NNUE_VERIFY_DENSITY,
    STR_UCI_ERROR_NNUE_VERIFY_FAIL,
    STR_CLI_ERROR_NNUE_VERIFY_FAIL,
    STR_UCI_NNUE_LOAD_SUCCESS,
    STR_CLI_NNUE_LOAD_SUCCESS,
    STR_CLI_NNUE_STARTUP_FOUND_DEFAULT,
    STR_CLI_NNUE_STARTUP_FALLBACK_BASELINE,
    STR_CLI_NNUE_STARTUP_BASELINE_ACTIVE,

    /* State Verification Strings */
    STR_STATE_VERIFY_START,
    STR_STATE_VERIFY_PASS,
    STR_STATE_VERIFY_FAIL,

    /* UCI Protocol Strings */
    STR_UCI_ID_NAME,
    STR_UCI_ID_AUTHOR,
    STR_UCI_OK,
    STR_UCI_READY_OK,
    STR_UCI_UNKNOWN_COMMAND,
    STR_UCI_UNKNOWN_PARAMETER,
    STR_UCI_STOP_ABORT,
    STR_UCI_GO_PERFT_START,
    STR_UCI_GO_EVAL_START,
    STR_UCI_INFO_LINE,
    STR_UCI_INFO_MATE_LINE,
    STR_UCI_INFO_LOWERBOUND_LINE,
    STR_UCI_INFO_UPPERBOUND_LINE,
    STR_UCI_BESTMOVE,

    /* UCI Options Definitions */
    STR_OPTION_HASH,
    STR_OPTION_THREADS,
    STR_OPTION_SYZYGY_PATH,
    STR_OPTION_OWN_BOOK,
    STR_OPTION_BOOK_DEPTH,
    STR_OPTION_UCI_CHESS960,
    STR_OPTION_PONDER,
    STR_OPTION_MOVE_OVERHEAD,
    STR_OPTION_EVAL_FILE,
    STR_OPTION_NNUE_FILE,

    /* Array Bounds Guard */
    STR_COUNT
} str_id_t;

/* Retrieves raw string literal pointer by string ID */
const char* literals_get_str(str_id_t str_id);

/* Directly prints plain string literal to standard output */
void literals_print_str(str_id_t str_id);

/* Formatted string printer supporting printf-style arguments */
void literals_print_str_fmt(str_id_t str_id, ...);

#endif /* OCTOPUS_LITERALS_H */
