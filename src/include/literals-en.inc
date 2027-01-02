/* ========================================================================= */
/* src/literals-en.inc - English Localization Literals Catalog Definitions  */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

/* CLI Framework & Initialization Strings */
DEFINE_STR(STR_CLI_USAGE_HELP,
           "Octopus Chess Engine\n"
           "Usage: octopus [options]\n\n"
           "Options:\n"
           "  -h, --help               Display this help message and exit\n"
           "  -v, --version            Display engine version and author information\n"
           "      --uci                Launch interactive Universal Chess Interface (UCI) gateway\n"
           "      --nnue-file <path>   Specify path to external NNUE binary weights file (.nnue/.bin)\n"
           "      --eval-diag          Run NNUE evaluation diagnostic suite\n"
           "      --eval-weights <path> [Deprecated] Specify path to NNUE binary weights file\n"
           "      --load-dataset <path> Ingest and verify position evaluation dataset (.binpack)\n"
           "      --verify-state       Run structural invariant checks on board state\n"
           "      --perft <depth>      Execute perft move generation benchmark to specified depth\n")

DEFINE_STR(STR_CLI_VERSION,
           "id name Octopus " OCTOPUS_BUILD_TAG "\nid author Octopus Development Team\n")

DEFINE_STR(STR_CLI_ERROR_UNKNOWN_FLAG,
           "[ERROR] Unknown CLI flag '%s'. Use --help for usage.\n")

DEFINE_STR(STR_CLI_ERROR_MISSING_ARG,
           "[ERROR] Missing required argument for flag '%s'.\n")

/* NNUE Layer 5 Diagnostic Strings */
DEFINE_STR(STR_EVAL_DIAG_START,
           "[INFO] Starting Layer 5 HalfKAv2_hm NNUE Diagnostics...\n")

DEFINE_STR(STR_EVAL_DIAG_ACCUMULATOR_PASS,
           "[PASS] Accumulator parity verification succeeded.\n")

DEFINE_STR(STR_EVAL_DIAG_ACCUMULATOR_FAIL,
           "[FAIL] Accumulator desynchronization detected!\n")

DEFINE_STR(STR_EVAL_DIAG_SIMD_PASS,
           "[PASS] AVX-512 VNNI SIMD forward pass completed successfully.\n")

DEFINE_STR(STR_EVAL_DIAG_QUANTIZATION_PASS,
           "[PASS] MTD(f) step quantization mask (score & ~0x03) verified.\n")

DEFINE_STR(STR_EVAL_WEIGHTS_LOADED,
           "[INFO] Successfully loaded NNUE binary weights from '%s'.\n")

DEFINE_STR(STR_EVAL_WEIGHTS_FAIL,
           "[ERROR] Failed to load NNUE binary weights from '%s'.\n")

DEFINE_STR(STR_EVAL_DATASET_START,
           "[INFO] Opening position dataset '%s' for NNUE diagnostic ingestion...\n")

DEFINE_STR(STR_EVAL_DATASET_SUMMARY,
           "=====================================================\n"
           "  Dataset Evaluation & Verification Summary\n"
           "=====================================================\n"
           "  Positions Processed : %llu\n"
           "  Acc Parity Verifies : %llu / %llu (%s)\n"
           "  Score Range (cp)    : min=%d, max=%d, avg=%.2f\n"
           "  Execution Throughput: %.2f positions/sec\n"
           "=====================================================\n")

DEFINE_STR(STR_EVAL_DATASET_FAIL,
           "[ERROR] Failed to read or parse position dataset '%s'.\n")

/* NNUE Weight Loading & Verification Gateway Strings */
DEFINE_STR(STR_UCI_ERROR_NNUE_SEARCH_ACTIVE,
           "info string Error: Cannot change NNUEFile while search is active\n")

DEFINE_STR(STR_CLI_ERROR_NNUE_SEARCH_ACTIVE,
           "[ERROR] Cannot load NNUE weights while search is active.\n")

DEFINE_STR(STR_UCI_ERROR_NNUE_FILE_NOT_FOUND,
           "info string Error: NNUE file '%s' not found or inaccessible\n")

DEFINE_STR(STR_CLI_ERROR_NNUE_FILE_NOT_FOUND,
           "[ERROR] NNUE file '%s' not found or inaccessible.\n")

DEFINE_STR(STR_UCI_ERROR_NNUE_FILE_SIZE,
           "info string Error: NNUE file '%s' size mismatch (%ld bytes, expected %ld bytes)\n")

DEFINE_STR(STR_CLI_ERROR_NNUE_FILE_SIZE,
           "[ERROR] NNUE file '%s' size mismatch (%ld bytes, expected %ld bytes).\n")

DEFINE_STR(STR_UCI_ERROR_NNUE_VERIFY_DENSITY,
           "info string Error: NNUE file '%s' failed Area A density check (non-zero ratio: %.2f%% < 10.00%%)\n")

DEFINE_STR(STR_CLI_ERROR_NNUE_VERIFY_DENSITY,
           "[ERROR] NNUE file '%s' failed Area A density check (non-zero ratio: %.2f%% < 10.00%%).\n")

DEFINE_STR(STR_UCI_ERROR_NNUE_VERIFY_FAIL,
           "info string Error: Candidate NNUE file '%s' failed positional accuracy verification\n")

DEFINE_STR(STR_CLI_ERROR_NNUE_VERIFY_FAIL,
           "[ERROR] Candidate NNUE file '%s' failed verification. Reverting to active weight set.\n")

DEFINE_STR(STR_UCI_NNUE_LOAD_SUCCESS,
           "info string NNUE file '%s' successfully loaded and passed verification\n")

DEFINE_STR(STR_CLI_NNUE_LOAD_SUCCESS,
           "[SUCCESS] NNUE file '%s' successfully loaded and passed verification.\n")

DEFINE_STR(STR_CLI_NNUE_STARTUP_FOUND_DEFAULT,
           "[INFO] Found default NNUE weights at '%s'. Loading and verifying...\n")

DEFINE_STR(STR_CLI_NNUE_STARTUP_FALLBACK_BASELINE,
           "[INFO] Default 'octopus.nnue' failed verification. Falling back to hard-coded baseline weights.\n")

DEFINE_STR(STR_CLI_NNUE_STARTUP_BASELINE_ACTIVE,
           "[INFO] No external NNUE file specified or found. Using hard-coded default baseline weights.\n")

/* State Verification Strings */
DEFINE_STR(STR_STATE_VERIFY_START,
           "[INFO] Running Board State Structural Verification...\n")

DEFINE_STR(STR_STATE_VERIFY_PASS,
           "[PASS] Board state structural validation passed.\n")

DEFINE_STR(STR_STATE_VERIFY_FAIL,
           "[FAIL] Board state structural validation failed!\n")

/* UCI Protocol Strings */
DEFINE_STR(STR_UCI_ID_NAME,
           "id name Octopus " OCTOPUS_BUILD_TAG "\n")

DEFINE_STR(STR_UCI_ID_AUTHOR,
           "id author Octopus Development Team\n")

DEFINE_STR(STR_UCI_OK,
           "uciok\n")

DEFINE_STR(STR_UCI_READY_OK,
           "readyok\n")

DEFINE_STR(STR_UCI_UNKNOWN_COMMAND,
           "info string Unknown command '%s'\n")

DEFINE_STR(STR_UCI_UNKNOWN_PARAMETER,
           "info string Unknown parameter '%s'\n")

DEFINE_STR(STR_UCI_STOP_ABORT,
           "info string Process stopped\nbestmove 0000\n")

DEFINE_STR(STR_UCI_GO_PERFT_START,
           "[INFO] Executing perft benchmark (depth=%u)...\n")

DEFINE_STR(STR_UCI_GO_EVAL_START,
           "[INFO] Running Layer 5 HalfKAv2_hm NNUE evaluation...\n")

DEFINE_STR(STR_UCI_INFO_LINE,
           "info depth %d seldepth %d score cp %d nodes %llu nps %llu hashfull %d time %lld pv %s\n")

DEFINE_STR(STR_UCI_INFO_MATE_LINE,
           "info depth %d seldepth %d score mate %d nodes %llu nps %llu hashfull %d time %lld pv %s\n")

DEFINE_STR(STR_UCI_INFO_LOWERBOUND_LINE,
           "info depth %d seldepth %d score cp %d lowerbound nodes %llu nps %llu hashfull %d time %lld pv %s\n")

DEFINE_STR(STR_UCI_INFO_UPPERBOUND_LINE,
           "info depth %d seldepth %d score cp %d upperbound nodes %llu nps %llu hashfull %d time %lld pv %s\n")

DEFINE_STR(STR_UCI_BESTMOVE,
           "bestmove %s\n")

/* UCI Option Lines */
DEFINE_STR(STR_OPTION_HASH,
           "option name Hash type spin default 32 min 1 max 131072\n")

DEFINE_STR(STR_OPTION_THREADS,
           "option name Threads type spin default 16 min 1 max 128\n")

DEFINE_STR(STR_OPTION_SYZYGY_PATH,
           "option name SyzygyPath type string default <empty>\n")

DEFINE_STR(STR_OPTION_OWN_BOOK,
           "option name OwnBook type check default true\n")

DEFINE_STR(STR_OPTION_BOOK_DEPTH,
           "option name BookDepth type spin default 30 min 1 max 100\n")

DEFINE_STR(STR_OPTION_UCI_CHESS960,
           "option name UCI_Chess960 type check default false\n")

DEFINE_STR(STR_OPTION_PONDER,
           "option name Ponder type check default true\n")

DEFINE_STR(STR_OPTION_MOVE_OVERHEAD,
           "option name Move Overhead type spin default 10 min 0 max 5000\n")

DEFINE_STR(STR_OPTION_EVAL_FILE,
           "option name EvalFile type string default <empty>\n")

DEFINE_STR(STR_OPTION_NNUE_FILE,
           "option name NNUEFile type string default <empty>\n")
