/* =========================================================================
 * src/uci/uci_handlers.c - Layer 7-a: Dedicated UCI Command Handlers
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "uci_handlers.h"
#include "uci.h"
#include "uci_position.h"
#include "uci_display.h"
#include "uci_options.h"
#include "uci_time.h"
#include "search_root.h"
#include "search_smp.h"
#include "literals.h"
#include "bitboards.h"
#include "eval.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

void octopus_uci_handler_uci(const char* args) {
    (void)args;
    uci_state_t* state = octopus_uci_get_state();
    state->uci_handshake_done = true;
    literals_print_str(STR_UCI_ID_NAME);
    literals_print_str(STR_UCI_ID_AUTHOR);
    octopus_uci_print_options();
    literals_print_str(STR_UCI_OK);
}

void octopus_uci_handler_quit(const char* args) {
    (void)args;
    uci_state_t* state = octopus_uci_get_state();
    if (octopssp_search_is_active()) {
        octopssp_search_quit_async();
    }
    octopssp_smp_shutdown();
    state->quit_flag = true;
}

void octopus_uci_handler_isready(const char* args) {
    (void)args;
    uci_state_t* state = octopus_uci_get_state();
    octopus_board_check(&state->current_board);
    literals_print_str(STR_UCI_READY_OK);
}

void octopus_uci_handler_setoption(const char* args) {
    octopus_uci_cmd_setoption(args);
}

void octopus_uci_handler_position(const char* args) {
    octopus_uci_cmd_position(args);
}

void octopus_uci_handler_go(const char* args) {
    if (!args) args = "";

    /* Trim leading whitespace */
    while (*args && isspace((unsigned char)*args)) args++;

    uci_state_t* state = octopus_uci_get_state();

    if (strncmp(args, "perft", 5) == 0) {
        const char* p = args + 5;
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
        state->is_searching = true;
        literals_print_str_fmt(STR_UCI_GO_PERFT_START, (unsigned int)depth);
        state->is_searching = false;
        return;
    }

    if (strcmp(args, "eval") == 0) {
        state->is_searching = true;
        literals_print_str(STR_UCI_GO_EVAL_START);
        state->is_searching = false;
        return;
    }

    uci_go_params_t params;
    octopus_uci_parse_go_params(args, &params);

    uci_options_t* opts = octopus_uci_get_options();
    int move_overhead = (int)opts->move_overhead;

    color_t active_color = state->active_color;

    uci_time_allocate_ply(&g_time_control, active_color, &params, move_overhead, state->current_state.game_ply);

    /* Dispatch search asynchronously */
    octopssp_search_start_async(&params);
}

void octopus_uci_handler_stop(const char* args) {
    (void)args;
    uci_state_t* state = octopus_uci_get_state();
    if (octopssp_search_is_active()) {
        octopssp_search_stop_async();
        state->is_searching = false;
    } else {
        state->is_searching = false;
        literals_print_str(STR_UCI_STOP_ABORT);
    }
}

void octopus_uci_handler_ponderhit(const char* args) {
    (void)args;
    octopssp_search_ponderhit();
}

void octopus_uci_handler_display(const char* args) {
    (void)args;
    uci_state_t* state = octopus_uci_get_state();
    octopus_uci_cmd_display(&state->current_board, &state->current_state);
}

void octopus_uci_handler_ucinewgame(const char* args) {
    (void)args;
    uci_state_t* state = octopus_uci_get_state();
    if (octopssp_search_is_active()) {
        octopssp_search_stop_async();
    }
    octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &state->current_board, &state->current_state);
    state->active_color = COLOR_WHITE;
}
