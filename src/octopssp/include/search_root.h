/* =========================================================================
 * src/octopssp/include/search_root.h - Layer 7-b: Root Engine Header
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSSP_SEARCH_ROOT_H
#define OCTOPSSP_SEARCH_ROOT_H

#include <stdint.h>
#include <stdbool.h>
#include "types.h"
#include "search.h"
#include "uci_parser.h"

/* Main root search driver with Lazy SMP coordination, MTD(f) convergence, and PV stashing */
uint16_t octopssp_search_root(board_t* brd, state_info_t* st, const uci_go_params_t* params);

/* Asynchronous search worker entry points */
void octopssp_search_start_async(const uci_go_params_t* params);
void octopssp_search_stop_async(void);
void octopssp_search_ponderhit(void);
void octopssp_search_quit_async(void);
bool octopssp_search_is_active(void);

#endif /* OCTOPSSP_SEARCH_ROOT_H */
