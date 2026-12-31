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

    uci_go_params_t params;
    octopus_uci_parse_go_params(args, &params);

    uci_options_t* opts = octopus_uci_get_options();
    int move_overhead = (int)opts->move_overhead;

    color_t active_color = (state->game_ply % 2 == 0) ? COLOR_WHITE : COLOR_BLACK;

    uci_time_allocate(&g_time_control, active_color, &params, move_overhead);

    if (*args == '\0') {
        /* Bare 'go' command execution */
        octopus_board_check(&state->current_board);
        state->is_searching = true;
        int16_t score = octopssp_eval_position(&state->current_board, &state->current_state);
        (void)score;
        state->is_searching = false;
        literals_print_str(STR_UCI_GO_EVAL_START);
        return;
    }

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

    /* Unrecognized option/parameter fallthrough */
    octopus_uci_print_unknown_param(args);
}

void octopus_uci_handler_stop(const char* args) {
    (void)args;
    uci_state_t* state = octopus_uci_get_state();
    atomic_store(&g_time_control.stop_flag, true);
    if (!state->is_searching) {
        return;
    }
    state->is_searching = false;
    literals_print_str(STR_UCI_STOP_ABORT);
}

void octopus_uci_handler_display(const char* args) {
    (void)args;
    uci_state_t* state = octopus_uci_get_state();
    octopus_uci_cmd_display(&state->current_board, &state->current_state);
}

void octopus_uci_handler_ucinewgame(const char* args) {
    (void)args;
    uci_state_t* state = octopus_uci_get_state();
    octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &state->current_board, &state->current_state);
}
