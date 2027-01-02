/* =========================================================================
 * src/uci/uci_handlers.h - Layer 7-a: Dedicated UCI Command Handlers Header
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_UCI_HANDLERS_H
#define OCTOPUS_UCI_HANDLERS_H

#include <stdbool.h>

/* Command handler callback routines matching standard command signature */
void octopus_uci_handler_uci(const char* args);
void octopus_uci_handler_quit(const char* args);
void octopus_uci_handler_isready(const char* args);
void octopus_uci_handler_setoption(const char* args);
void octopus_uci_handler_position(const char* args);
void octopus_uci_handler_go(const char* args);
void octopus_uci_handler_stop(const char* args);
void octopus_uci_handler_ponderhit(const char* args);
void octopus_uci_handler_display(const char* args);
void octopus_uci_handler_ucinewgame(const char* args);

#endif /* OCTOPUS_UCI_HANDLERS_H */
