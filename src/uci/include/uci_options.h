/* =========================================================================
 * src/uci/uci_options.h - Layer 7-a: Engine Option Table & State Storage
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_UCI_OPTIONS_H
#define OCTOPUS_UCI_OPTIONS_H

#include <stdbool.h>
#include <stdint.h>
#include "types.h"

typedef struct {
    uint32_t hash_size_mb;
    uint32_t num_threads;
    bool own_book;
    uint32_t book_depth;
    bool ponder;
    bool uci_chess960;
    uint32_t move_overhead;
    char syzygy_path[256];
    char nnue_file_path[256];
} uci_options_t;

/* Global engine option accessor */
uci_options_t* octopus_uci_get_options(void);

/* Computes per-table TT and QTT sizes (in MB) bounded by total Hash budget */
void octopus_uci_calc_hash_budgets(uint32_t total_hash_mb, size_t* out_main_tt_mb, size_t* out_qtt_mb);

/* Resets options to default specification limits */
void octopus_uci_options_init_defaults(void);

/* Processes UCI 'setoption' command strings (const-safe) */
void octopus_uci_cmd_setoption(const char* args_str);

/* Outputs formatted UCI option definitions to stdout via string catalog */
void octopus_uci_print_options(void);

#endif /* OCTOPUS_UCI_OPTIONS_H */
