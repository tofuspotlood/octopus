/* =========================================================================
 * src/uci/uci_display.h - Layer 7-a: Board Visualizer & Diagnostic Formatting
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_UCI_DISPLAY_H
#define OCTOPUS_UCI_DISPLAY_H

#include "types.h"
#include "chess.h"
#include "state_info.h"

/* Renders 8x8 ASCII board representation and state metadata to stdout */
void octopus_uci_cmd_display(const board_t* brd, const state_info_t* st);

#endif /* OCTOPUS_UCI_DISPLAY_H */
