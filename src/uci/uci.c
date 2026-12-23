/* =========================================================================
 * src/uci/uci.c - Layer 7-a: Main UCI Gateway Command Parser & Loop
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "uci.h"
#include "uci_position.h"
#include "uci_display.h"
#include "uci_options.h"
#include "literals.h"
#include "bitboards.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static uci_state_t g_uci_state;

uci_state_t* octopus_uci_get_state(void) {
    return &g_uci_state;
}

void octopus_uci_init(void) {
    memset(&g_uci_state, 0, sizeof(g_uci_state));
    octopus_uci_options_init_defaults();
    octopus_fen_parse(OCTOPUS_STARTPOS_FEN, &g_uci_state.current_board, &g_uci_state.current_state);
    g_uci_state.quit_flag = false;
}

void octopus_uci_execute_line(char* line_buf) {
    if (!line_buf) return;

    /* Trim leading whitespace */
    char* cmd = line_buf;
    while (*cmd && isspace((unsigned char)*cmd)) cmd++;

    if (*cmd == '\0') return;

    /* Trim trailing whitespace and newlines */
    size_t len = strlen(cmd);
    while (len > 0 && (cmd[len - 1] == '\r' || cmd[len - 1] == '\n' || cmd[len - 1] == ' ' || cmd[len - 1] == '\t')) {
        cmd[--len] = '\0';
    }

    if (len == 0) return;

    /* Command Dispatch Table */
    if (strcmp(cmd, "uci") == 0) {
        literals_print_str(STR_UCI_ID_NAME);
        literals_print_str(STR_UCI_ID_AUTHOR);
        octopus_uci_print_options();
        literals_print_str(STR_UCI_OK);
    } else if (strcmp(cmd, "isready") == 0) {
        octopus_board_check(&g_uci_state.current_board);
        literals_print_str(STR_UCI_READY_OK);
    } else if (strncmp(cmd, "setoption", 9) == 0) {
        octopus_uci_cmd_setoption(cmd + 9);
    } else if (strncmp(cmd, "position", 8) == 0) {
        octopus_uci_cmd_position(cmd + 8);
    } else if (strcmp(cmd, "d") == 0 || strcmp(cmd, "display") == 0) {
        octopus_uci_cmd_display(&g_uci_state.current_board, &g_uci_state.current_state);
    } else if (strcmp(cmd, "ucinewgame") == 0) {
        octopus_fen_parse(OCTOPUS_STARTPOS_FEN, &g_uci_state.current_board, &g_uci_state.current_state);
    } else if (strcmp(cmd, "quit") == 0 || strcmp(cmd, "exit") == 0) {
        g_uci_state.quit_flag = true;
    } else {
        literals_print_str(STR_UCI_UNKNOWN_COMMAND);
    }
}

void octopus_uci_loop(void) {
    char line_buf[OCTOPUS_UCI_CMD_BUFFER_SIZE];

    while (!g_uci_state.quit_flag) {
        if (fgets(line_buf, sizeof(line_buf), stdin) == NULL) {
            break;
        }
        octopus_uci_execute_line(line_buf);
    }
}
