/* =========================================================================
 * src/uci/uci_parser.c - Layer 7-a: Macro-Driven Table Command Parser
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "uci_parser.h"
#include "uci_handlers.h"
#include "uci.h"
#include "literals.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* X-Macro Instantiation of Dispatch Table */
static const uci_cmd_entry_t g_uci_cmd_table[UCI_CMD_COUNT] = {
#define DEFINE_UCI_CMD_ENTRY(id, name, mode, pre_hs, handler) \
    { id, name, sizeof(name) - 1, mode, pre_hs, handler },
    UCI_COMMAND_TABLE(DEFINE_UCI_CMD_ENTRY)
#undef DEFINE_UCI_CMD_ENTRY
};

void octopus_uci_parse_go_params(const char* args, uci_go_params_t* params) {
    if (!params) return;
    memset(params, 0, sizeof(*params));

    if (!args || *args == '\0') return;

    char buf[1024];
    strncpy(buf, args, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char* token = strtok(buf, " \t\r\n");
    while (token) {
        if (strcmp(token, "wtime") == 0) {
            token = strtok(NULL, " \t\r\n");
            if (token) params->wtime = atoll(token);
        } else if (strcmp(token, "btime") == 0) {
            token = strtok(NULL, " \t\r\n");
            if (token) params->btime = atoll(token);
        } else if (strcmp(token, "winc") == 0) {
            token = strtok(NULL, " \t\r\n");
            if (token) params->winc = atoll(token);
        } else if (strcmp(token, "binc") == 0) {
            token = strtok(NULL, " \t\r\n");
            if (token) params->binc = atoll(token);
        } else if (strcmp(token, "movestogo") == 0) {
            token = strtok(NULL, " \t\r\n");
            if (token) params->movestogo = atoi(token);
        } else if (strcmp(token, "depth") == 0) {
            token = strtok(NULL, " \t\r\n");
            if (token) params->depth = atoi(token);
        } else if (strcmp(token, "nodes") == 0) {
            token = strtok(NULL, " \t\r\n");
            if (token) params->nodes = (uint64_t)atoll(token);
        } else if (strcmp(token, "movetime") == 0) {
            token = strtok(NULL, " \t\r\n");
            if (token) params->movetime = atoll(token);
        } else if (strcmp(token, "infinite") == 0) {
            params->infinite = true;
        } else if (strcmp(token, "ponder") == 0) {
            params->ponder = true;
        }
        token = strtok(NULL, " \t\r\n");
    }
}

void octopus_uci_parse_line(const char* line_buf) {
    if (!line_buf) return;

    /* Trim leading whitespace */
    const char* cmd = line_buf;
    while (*cmd && isspace((unsigned char)*cmd)) cmd++;
    if (*cmd == '\0') return;

    /* Copy to clean local buffer and trim trailing whitespace/newlines */
    char clean_cmd[OCTOPUS_UCI_CMD_BUFFER_SIZE];
    strncpy(clean_cmd, cmd, sizeof(clean_cmd) - 1);
    clean_cmd[sizeof(clean_cmd) - 1] = '\0';

    size_t len = strlen(clean_cmd);
    while (len > 0 && (clean_cmd[len - 1] == '\r' || clean_cmd[len - 1] == '\n' || 
                       clean_cmd[len - 1] == ' '  || clean_cmd[len - 1] == '\t')) {
        clean_cmd[--len] = '\0';
    }
    if (len == 0) return;

    uci_state_t* state = octopus_uci_get_state();

    /* Uniform Table-Driven Match & Dispatch Loop */
    for (size_t i = 0; i < UCI_CMD_COUNT; i++) {
        const uci_cmd_entry_t* entry = &g_uci_cmd_table[i];

        /* Handshake Gate Enforcement: Filter commands requiring prior 'uci' handshake */
        if (!state->uci_handshake_done && !entry->allow_pre_handshake) {
            continue;
        }

        switch (entry->match_mode) {
            case UCI_MATCH_EXACT: {
                if (strcmp(clean_cmd, entry->name) == 0) {
                    entry->handler(NULL);
                    return;
                }
                break;
            }

            case UCI_MATCH_NO_ARGS: {
                if (strncmp(clean_cmd, entry->name, entry->name_len) == 0) {
                    char delim = clean_cmd[entry->name_len];
                    if (delim != '\0' && !isspace((unsigned char)delim)) {
                        /* Command name mismatch (e.g., 'isreadyyy') */
                        octopus_uci_print_unknown_cmd(clean_cmd);
                        return;
                    }
                    const char* p = clean_cmd + entry->name_len;
                    while (*p && isspace((unsigned char)*p)) p++;
                    if (*p != '\0') {
                        /* Extra unexpected parameter (e.g., 'isready foo' or 'd bar') */
                        octopus_uci_print_unknown_param(p);
                        return;
                    }
                    entry->handler(NULL);
                    return;
                }
                break;
            }

            case UCI_MATCH_WITH_ARGS: {
                if (strncmp(clean_cmd, entry->name, entry->name_len) == 0) {
                    char delim = clean_cmd[entry->name_len];
                    if (delim != '\0' && !isspace((unsigned char)delim)) {
                        /* Command name mismatch (e.g., 'positionn') */
                        octopus_uci_print_unknown_cmd(clean_cmd);
                        return;
                    }
                    const char* args = clean_cmd + entry->name_len;
                    while (*args && isspace((unsigned char)*args)) args++;
                    entry->handler(args);
                    return;
                }
                break;
            }
        }
    }

    /* Post-handshake fallthrough for unrecognized commands */
    if (state->uci_handshake_done) {
        octopus_uci_print_unknown_cmd(clean_cmd);
    }
}
