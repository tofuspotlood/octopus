/* =========================================================================
 * src/strings.c - String Catalog Table & Dispatcher Implementation
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "strings.h"
#include <stdio.h>

static const char* const msg_table[MSG_COUNT] = {
    [MSG_CLI_USAGE_HELP] =
        "Octopus Chess Engine CLI Monitoring & Diagnostics Platform\n"
        "Usage: octopus [options]\n\n"
        "Options:\n"
        "  --help, -h               Show this help message and exit\n"
        "  --version, -v            Display engine version and build tag\n"
        "  --eval-diag              Run Layer 5 HalfKA NNUE evaluation & accumulator diagnostics\n"
        "  --load-dataset <file>    Load training/position dataset file for NNUE verification\n"
        "  --verify-state           Run board state invariant checks (-DVERIFY_STATE)\n"
        "  --perft <depth>          Run multi-depth perft benchmark harness\n"
        "  --uci                    Start Layer 7 UCI protocol mode (gateway fallthrough)\n",

    [MSG_CLI_VERSION] =
        "id name Octopus " OCTOPUS_BUILD_TAG "\n"
        "id author OctoPSSP Development Team\n",

    [MSG_CLI_ERROR_UNKNOWN_FLAG] =
        "Error: Unrecognized command-line flag '%s'. Use --help for usage.\n",

    [MSG_CLI_ERROR_MISSING_ARG] =
        "Error: Option '%s' requires a valid file path or numeric argument.\n",

    [MSG_EVAL_DIAG_START] =
        "=====================================================\n"
        "  Starting Layer 5 HalfKA NNUE Diagnostic Suite      \n"
        "=====================================================\n",

    [MSG_EVAL_DIAG_ACCUMULATOR_PASS] =
        "[PASS] HalfKA Accumulator incremental vs. fresh recalculation parity verified.\n",

    [MSG_EVAL_DIAG_ACCUMULATOR_FAIL] =
        "[FAIL] HalfKA Accumulator state desynchronization detected!\n",

    [MSG_EVAL_DIAG_SIMD_PASS] =
        "[PASS] AVX-512 / SIMD Squared Clipped ReLU forward inference verified.\n",

    [MSG_EVAL_DIAG_QUANTIZATION_PASS] =
        "[PASS] Evaluation step quantization (score & ~0x03) verified.\n",

    [MSG_EVAL_DATASET_START] =
        "[INFO] Opening position dataset '%s' for NNUE diagnostic ingestion...\n",

    [MSG_EVAL_DATASET_SUMMARY] =
        "=====================================================\n"
        "  Dataset Evaluation & Verification Summary          \n"
        "=====================================================\n"
        "  Positions Processed : %llu\n"
        "  Acc Parity Verifies : %llu / %llu (%s)\n"
        "  Score Range (cp)    : min=%d, max=%d, avg=%.2f\n"
        "  Execution Throughput: %.2f positions/sec\n"
        "=====================================================\n",

    [MSG_EVAL_DATASET_FAIL] =
        "[ERROR] Failed to open dataset file '%s' for ingestion.\n",

    [MSG_STATE_VERIFY_START] =
        "[INFO] Executing comprehensive board state invariant verification...\n",

    [MSG_STATE_VERIFY_PASS] =
        "[PASS] All dual-perspective board invariants, attack masks, and pin rays intact.\n",

    [MSG_STATE_VERIFY_FAIL] =
        "[FAIL] Board state invariant violation detected!\n",

    [MSG_UCI_STUB_START] =
        "[INFO] Initializing Layer 7 UCI protocol gateway fallback mode...\n"
};

const char* strings_get_str(msg_id_t msg_id) {
    if (msg_id < 0 || msg_id >= MSG_COUNT) {
        return "";
    }
    return msg_table[msg_id];
}

void strings_print_msg(msg_id_t msg_id) {
    const char* str = strings_get_str(msg_id);
    if (str != NULL && str[0] != '\0') {
        fputs(str, stdout);
        fflush(stdout);
    }
}

void strings_print_msg_fmt(msg_id_t msg_id, ...) {
    const char* fmt = strings_get_str(msg_id);
    if (fmt != NULL && fmt[0] != '\0') {
        va_list args;
        va_start(args, msg_id);
        vprintf(fmt, args);
        va_end(args);
        fflush(stdout);
    }
}
