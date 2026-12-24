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
#include "eval.h"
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
    g_uci_state.uci_handshake_done = false;
    g_uci_state.is_searching = false;
}

void octopus_uci_print_unknown_cmd(const char* raw_cmd) {
    if (!raw_cmd) raw_cmd = "";
    while (*raw_cmd && isspace((unsigned char)*raw_cmd)) raw_cmd++;

    if (*raw_cmd == '\0') {
        literals_print_str_fmt(STR_UCI_UNKNOWN_COMMAND, "empty");
        return;
    }

    char safe_token[64];
    size_t i = 0;
    while (raw_cmd[i] != '\0' && !isspace((unsigned char)raw_cmd[i]) && i < sizeof(safe_token) - 1) {
        safe_token[i] = isprint((unsigned char)raw_cmd[i]) ? raw_cmd[i] : '?';
        i++;
    }
    safe_token[i] = '\0';

    if (i == 0) {
        strcpy(safe_token, "empty");
    }

    literals_print_str_fmt(STR_UCI_UNKNOWN_COMMAND, safe_token);
}

void octopus_uci_print_unknown_param(const char* raw_param) {
    if (!raw_param) raw_param = "";
    while (*raw_param && isspace((unsigned char)*raw_param)) raw_param++;

    if (*raw_param == '\0') {
        literals_print_str_fmt(STR_UCI_UNKNOWN_PARAMETER, "empty");
        return;
    }

    char safe_token[64];
    size_t i = 0;
    while (raw_param[i] != '\0' && !isspace((unsigned char)raw_param[i]) && i < sizeof(safe_token) - 1) {
        safe_token[i] = isprint((unsigned char)raw_param[i]) ? raw_param[i] : '?';
        i++;
    }
    safe_token[i] = '\0';

    if (i == 0) {
        strcpy(safe_token, "empty");
    }

    literals_print_str_fmt(STR_UCI_UNKNOWN_PARAMETER, safe_token);
}

void octopus_uci_cmd_stop(void) {
    if (!g_uci_state.is_searching) {
        /* Ignore stop command silently if no process is running */
        return;
    }
    g_uci_state.is_searching = false;
    literals_print_str(STR_UCI_STOP_ABORT);
}

void octopus_uci_cmd_go(const char* args_str) {
    if (!args_str) args_str = "";

    /* Trim leading whitespace */
    while (*args_str && isspace((unsigned char)*args_str)) args_str++;

    if (*args_str == '\0') {
        /* Bare 'go' command execution */
        octopus_board_check(&g_uci_state.current_board);
        g_uci_state.is_searching = true;
        int16_t score = octopssp_eval_position(&g_uci_state.current_board, &g_uci_state.current_state);
        (void)score;
        g_uci_state.is_searching = false;
        literals_print_str(STR_UCI_GO_EVAL_START);
        return;
    }

    if (strncmp(args_str, "perft", 5) == 0) {
        const char* p = args_str + 5;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0') {
            octopus_uci_print_unknown_param("perft");
            return;
        }
        int depth = atoi(p);
        if (depth <= 0) {
            octopus_uci_print_unknown_param(p);
            return;
        }
        g_uci_state.is_searching = true;
        literals_print_str_fmt(STR_UCI_GO_PERFT_START, (unsigned int)depth);
        g_uci_state.is_searching = false;
        return;
    }

    if (strcmp(args_str, "eval") == 0) {
        g_uci_state.is_searching = true;
        literals_print_str(STR_UCI_GO_EVAL_START);
        g_uci_state.is_searching = false;
        return;
    }

    /* Any unrecognized parameter/option/subcommand (e.g., 'to-infinity-and-beyond', 'infinite', 'depth 20') */
    octopus_uci_print_unknown_param(args_str);
}

void octopus_uci_execute_line(const char* line_buf) {
    if (!line_buf) return;

    /* Trim leading whitespace */
    const char* cmd = line_buf;
    while (*cmd && isspace((unsigned char)*cmd)) cmd++;

    if (*cmd == '\0') return;

    /* Copy to clean buffer for trailing whitespace trim */
    char clean_cmd[OCTOPUS_UCI_CMD_BUFFER_SIZE];
    strncpy(clean_cmd, cmd, sizeof(clean_cmd) - 1);
    clean_cmd[sizeof(clean_cmd) - 1] = '\0';

    size_t len = strlen(clean_cmd);
    while (len > 0 && (clean_cmd[len - 1] == '\r' || clean_cmd[len - 1] == '\n' || clean_cmd[len - 1] == ' ' || clean_cmd[len - 1] == '\t')) {
        clean_cmd[--len] = '\0';
    }

    if (len == 0) return;

    /* Handshake Initialization Gate:
     * Ignore all input preceding the 'uci' command (except quit/exit) */
    if (strcmp(clean_cmd, "uci") == 0) {
        g_uci_state.uci_handshake_done = true;
        literals_print_str(STR_UCI_ID_NAME);
        literals_print_str(STR_UCI_ID_AUTHOR);
        octopus_uci_print_options();
        literals_print_str(STR_UCI_OK);
        return;
    }

    if (strcmp(clean_cmd, "quit") == 0 || strcmp(clean_cmd, "exit") == 0) {
        g_uci_state.quit_flag = true;
        return;
    }

    if (!g_uci_state.uci_handshake_done) {
        /* Ignore input before 'uci' command silently without error message */
        return;
    }

    /* Standard Protocol Dispatcher Table (Post-Handshake) */
    if (strncmp(clean_cmd, "isready", 7) == 0) {
        if (clean_cmd[7] != '\0' && !isspace((unsigned char)clean_cmd[7])) {
            octopus_uci_print_unknown_cmd(clean_cmd);
        } else if (clean_cmd[7] != '\0') {
            const char* p = clean_cmd + 7;
            while (*p && isspace((unsigned char)*p)) p++;
            if (*p != '\0') {
                octopus_uci_print_unknown_param(p);
            } else {
                octopus_board_check(&g_uci_state.current_board);
                literals_print_str(STR_UCI_READY_OK);
            }
        } else {
            octopus_board_check(&g_uci_state.current_board);
            literals_print_str(STR_UCI_READY_OK);
        }
    } else if (strncmp(clean_cmd, "setoption", 9) == 0) {
        if (clean_cmd[9] != '\0' && !isspace((unsigned char)clean_cmd[9])) {
            octopus_uci_print_unknown_cmd(clean_cmd);
        } else {
            octopus_uci_cmd_setoption(clean_cmd + 9);
        }
    } else if (strncmp(clean_cmd, "position", 8) == 0) {
        if (clean_cmd[8] != '\0' && !isspace((unsigned char)clean_cmd[8])) {
            octopus_uci_print_unknown_cmd(clean_cmd);
        } else {
            octopus_uci_cmd_position(clean_cmd + 8);
        }
    } else if (strncmp(clean_cmd, "go", 2) == 0) {
        if (clean_cmd[2] != '\0' && !isspace((unsigned char)clean_cmd[2])) {
            octopus_uci_print_unknown_cmd(clean_cmd);
        } else {
            octopus_uci_cmd_go(clean_cmd + 2);
        }
    } else if (strncmp(clean_cmd, "stop", 4) == 0) {
        if (clean_cmd[4] != '\0' && !isspace((unsigned char)clean_cmd[4])) {
            octopus_uci_print_unknown_cmd(clean_cmd);
        } else if (clean_cmd[4] != '\0') {
            const char* p = clean_cmd + 4;
            while (*p && isspace((unsigned char)*p)) p++;
            if (*p != '\0') {
                octopus_uci_print_unknown_param(p);
            } else {
                octopus_uci_cmd_stop();
            }
        } else {
            octopus_uci_cmd_stop();
        }
    } else if (strcmp(clean_cmd, "d") == 0 || strcmp(clean_cmd, "display") == 0) {
        octopus_uci_cmd_display(&g_uci_state.current_board, &g_uci_state.current_state);
    } else if (strncmp(clean_cmd, "display", 7) == 0) {
        if (clean_cmd[7] != '\0' && !isspace((unsigned char)clean_cmd[7])) {
            octopus_uci_print_unknown_cmd(clean_cmd);
        } else {
            octopus_uci_print_unknown_param(clean_cmd + 7);
        }
    } else if (strncmp(clean_cmd, "d", 1) == 0 && isspace((unsigned char)clean_cmd[1])) {
        octopus_uci_print_unknown_param(clean_cmd + 1);
    } else if (strncmp(clean_cmd, "ucinewgame", 10) == 0) {
        if (clean_cmd[10] != '\0' && !isspace((unsigned char)clean_cmd[10])) {
            octopus_uci_print_unknown_cmd(clean_cmd);
        } else if (clean_cmd[10] != '\0') {
            const char* p = clean_cmd + 10;
            while (*p && isspace((unsigned char)*p)) p++;
            if (*p != '\0') {
                octopus_uci_print_unknown_param(p);
            } else {
                octopus_fen_parse(OCTOPUS_STARTPOS_FEN, &g_uci_state.current_board, &g_uci_state.current_state);
            }
        } else {
            octopus_fen_parse(OCTOPUS_STARTPOS_FEN, &g_uci_state.current_board, &g_uci_state.current_state);
        }
    } else {
        octopus_uci_print_unknown_cmd(clean_cmd);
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
