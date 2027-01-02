/* =========================================================================
 * src/uci/uci_nnuefile.h - Layer 7: NNUE Weight Importer & Verifier Gateway
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_UCI_NNUEFILE_H
#define OCTOPUS_UCI_NNUEFILE_H

#include <stdbool.h>

/* Default fallback 1-pawn value in internal NNUE score units */
#define OCTOPUS_DEFAULT_PAWN_VALUE 360

/**
 * Loads, verifies, and transactionally updates the active NNUE weight set.
 *
 * @param filepath Path to candidate .nnue / .bin binary file (or NULL/empty).
 * @param is_uci   true if invoked via UCI setoption; false if invoked via CLI.
 * @return true if weight set was successfully verified and swapped; false otherwise.
 */
bool octopus_nnuefile_load(const char* filepath, bool is_uci);

/**
 * Executes startup weight resolution when no explicit --nnue-file CLI option is supplied.
 * Sequence:
 *  1. Calls octopssp_nnue_init(NULL) to initialize baseline weights and factorizer tables.
 *  2. Looks for "octopus.nnue" in CWD or $OCTOPUS_DATA_DIR.
 *  3. If present, attempts verification and load; falls back to baseline on failure/absence.
 *
 * @param cli_weights_path Explicit path passed via CLI --nnue-file (or NULL if omitted).
 * @return true if weights (either external or baseline) are ready for evaluation.
 */
bool octopus_nnuefile_init_startup(const char* cli_weights_path);

/**
 * Returns the calibrated NNUE 1-pawn value in internal score units
 * used to normalize UCI centipawn output.
 */
int octopus_nnuefile_get_pawn_value(void);

#endif /* OCTOPUS_UCI_NNUEFILE_H */
