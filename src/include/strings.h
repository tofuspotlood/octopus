/* =========================================================================
 * src/strings.h - Centralized String Catalog Header for Octopus Ecosystem
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_STRINGS_H
#define OCTOPUS_STRINGS_H

#include <stdarg.h>
#include <stdbool.h>

#ifndef OCTOPUS_BUILD_TAG
#define OCTOPUS_BUILD_TAG "dist-b0-0000.000"
#endif

typedef enum {
    /* CLI Framework & Initialization Messages */
    MSG_CLI_USAGE_HELP = 0,
    MSG_CLI_VERSION,
    MSG_CLI_ERROR_UNKNOWN_FLAG,
    MSG_CLI_ERROR_MISSING_ARG,

    /* NNUE Layer 5 Diagnostic Messages */
    MSG_EVAL_DIAG_START,
    MSG_EVAL_DIAG_ACCUMULATOR_PASS,
    MSG_EVAL_DIAG_ACCUMULATOR_FAIL,
    MSG_EVAL_DIAG_SIMD_PASS,
    MSG_EVAL_DIAG_QUANTIZATION_PASS,
    MSG_EVAL_DATASET_START,
    MSG_EVAL_DATASET_SUMMARY,
    MSG_EVAL_DATASET_FAIL,

    /* State Verification Messages */
    MSG_STATE_VERIFY_START,
    MSG_STATE_VERIFY_PASS,
    MSG_STATE_VERIFY_FAIL,

    /* UCI Gateway Placeholder */
    MSG_UCI_STUB_START,

    /* Array Bounds Guard */
    MSG_COUNT
} msg_id_t;

/* Retrieves raw string literal pointer by message ID */
const char* strings_get_str(msg_id_t msg_id);

/* Directly prints plain message string to standard output */
void strings_print_msg(msg_id_t msg_id);

/* Formatted message printer supporting printf-style arguments */
void strings_print_msg_fmt(msg_id_t msg_id, ...);

#endif /* OCTOPUS_STRINGS_H */
