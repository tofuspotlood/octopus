/* =========================================================================
 * src/uci/uci.c - Layer 7-a: Main UCI Gateway State & Loop Execution
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "uci.h"
#include "uci_parser.h"
#include "uci_handlers.h"
#include "uci_position.h"
#include "uci_display.h"
#include "uci_options.h"
#include "literals.h"
#include "bitboards.h"
#include "eval.h"
#include "tt.h"
#include "qtt.h"
#include "search_smp.h"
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

    uci_options_t* opts = octopus_uci_get_options();
    size_t main_tt_mb = 0;
    size_t qtt_mb = 0;
    octopus_uci_calc_hash_budgets(opts->hash_size_mb, &main_tt_mb, &qtt_mb);

    octopssp_tt_init(main_tt_mb);
    octopssp_qtt_init(qtt_mb);
    octopssp_smp_init(opts->num_threads);

    octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &g_uci_state.current_board, &g_uci_state.current_state);
    g_uci_state.active_color = COLOR_WHITE;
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
    octopus_uci_handler_stop(NULL);
}

void octopus_uci_cmd_go(const char* args_str) {
    octopus_uci_handler_go(args_str);
}

void octopus_uci_execute_line(const char* line_buf) {
    octopus_uci_parse_line(line_buf);
}

void octopus_uci_loop(void) {
    char line_buf[OCTOPUS_UCI_CMD_BUFFER_SIZE];

    while (!g_uci_state.quit_flag) {
        if (fgets(line_buf, sizeof(line_buf), stdin) == NULL) {
            break;
        }
        octopus_uci_parse_line(line_buf);
    }
}
