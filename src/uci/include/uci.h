/* =========================================================================
 * src/uci/uci.h - Layer 7-a: Main UCI Gateway & Protocol Loop Header
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_UCI_H
#define OCTOPUS_UCI_H

#include <stdbool.h>
#include <stdint.h>
#include "types.h"
#include "chess.h"
#include "state_info.h"

#define OCTOPUS_UCI_CMD_BUFFER_SIZE 4096
#define MAX_MOVES_PER_GAME 2048

/* Overall Layer 7 UCI Gateway runtime state */
typedef struct {
    board_t current_board;
    state_info_t current_state;
    state_info_t history_stack[MAX_MOVES_PER_GAME];
    uint32_t game_ply;
    bool quit_flag;
    bool uci_handshake_done;
    bool is_searching;
} uci_state_t;

/* Global gateway state instance accessor */
uci_state_t* octopus_uci_get_state(void);

/* Initializes UCI gateway state, board, state_info, and default options */
void octopus_uci_init(void);

/* Primary interactive UCI command loop (non-blocking stdin polling) */
void octopus_uci_loop(void);

/* Single command dispatcher line parser (const-safe) */
void octopus_uci_execute_line(const char* line_buf);

/* Skeleton stop command handler to abort active search processes */
void octopus_uci_cmd_stop(void);

/* Search and benchmark command parser handler (go [perft <d> | eval]) */
void octopus_uci_cmd_go(const char* args_str);

/* Diagnostic Token Error Formatters */
void octopus_uci_print_unknown_cmd(const char* raw_cmd);
void octopus_uci_print_unknown_param(const char* raw_param);

#endif /* OCTOPUS_UCI_H */
