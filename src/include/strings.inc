/* ========================================================================= */
/* src/strings.inc - Centralized Message Catalog Definitions for Octopus     */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

/* CLI Framework & Initialization Messages */
DEFINE_MSG(MSG_CLI_USAGE_HELP,
           "Octopus Chess Engine CLI\nUsage: octopus [options]\n")

DEFINE_MSG(MSG_CLI_VERSION,
           "id name Octopus " OCTOPUS_BUILD_TAG "\nid author OctoPSSP Development Team\n")

DEFINE_MSG(MSG_CLI_ERROR_UNKNOWN_FLAG,
           "[ERROR] Unknown CLI flag '%s'. Use --help for usage.\n")

DEFINE_MSG(MSG_CLI_ERROR_MISSING_ARG,
           "[ERROR] Missing required argument for flag '%s'.\n")

/* NNUE Layer 5 Diagnostic Messages */
DEFINE_MSG(MSG_EVAL_DIAG_START,
           "[INFO] Starting Layer 5 HalfKAv2_hm NNUE Diagnostics...\n")

DEFINE_MSG(MSG_EVAL_DIAG_ACCUMULATOR_PASS,
           "[PASS] Accumulator parity verification succeeded.\n")

DEFINE_MSG(MSG_EVAL_DIAG_ACCUMULATOR_FAIL,
           "[FAIL] Accumulator desynchronization detected!\n")

DEFINE_MSG(MSG_EVAL_DIAG_SIMD_PASS,
           "[PASS] AVX-512 VNNI SIMD forward pass completed successfully.\n")

DEFINE_MSG(MSG_EVAL_DIAG_QUANTIZATION_PASS,
           "[PASS] MTD(f) step quantization mask (score & ~0x03) verified.\n")

DEFINE_MSG(MSG_EVAL_WEIGHTS_LOADED,
           "[INFO] Successfully loaded NNUE binary weights from '%s'.\n")

DEFINE_MSG(MSG_EVAL_WEIGHTS_FAIL,
           "[ERROR] Failed to load NNUE binary weights from '%s'.\n")

DEFINE_MSG(MSG_EVAL_DATASET_START,
           "[INFO] Opening position dataset '%s' for NNUE diagnostic ingestion...\n")

DEFINE_MSG(MSG_EVAL_DATASET_SUMMARY,
           "=====================================================\n"
           "  Dataset Evaluation & Verification Summary\n"
           "=====================================================\n"
           "  Positions Processed : %llu\n"
           "  Acc Parity Verifies : %llu / %llu (%s)\n"
           "  Score Range (cp)    : min=%d, max=%d, avg=%.2f\n"
           "  Execution Throughput: %.2f positions/sec\n"
           "=====================================================\n")

DEFINE_MSG(MSG_EVAL_DATASET_FAIL,
           "[ERROR] Failed to read or parse position dataset '%s'.\n")

/* State Verification Messages */
DEFINE_MSG(MSG_STATE_VERIFY_START,
           "[INFO] Running Board State Structural Verification...\n")

DEFINE_MSG(MSG_STATE_VERIFY_PASS,
           "[PASS] Board state structural validation passed.\n")

DEFINE_MSG(MSG_STATE_VERIFY_FAIL,
           "[FAIL] Board state structural validation failed!\n")

/* UCI Gateway Placeholder */
DEFINE_MSG(MSG_UCI_STUB_START,
           "[INFO] Initializing UCI Gateway Subsystem...\n")
