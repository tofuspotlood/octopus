/* =========================================================================
 * src/uci/uci_options.c - Layer 7-a: Engine Option Management Implementation
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "uci_options.h"
#include "uci.h"
#include "uci_nnuefile.h"
#include "eval.h"
#include "literals.h"
#include "tt.h"
#include "qtt.h"
#include "search_smp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

static uci_options_t g_uci_options;

uci_options_t* octopus_uci_get_options(void) {
    return &g_uci_options;
}

static size_t round_down_pow2_size(size_t val) {
    if (val == 0) {
        return 0;
    }
    size_t p2 = 1;
    while (p2 <= val / 2) {
        p2 *= 2;
    }
    return p2;
}

void octopus_uci_calc_hash_budgets(uint32_t total_hash_mb, size_t* out_main_tt_mb, size_t* out_qtt_mb) {
    size_t main_raw = (size_t)total_hash_mb / 3U;
    size_t qtt_raw  = (size_t)total_hash_mb / 6U;
    if (out_main_tt_mb) *out_main_tt_mb = round_down_pow2_size(main_raw);
    if (out_qtt_mb)     *out_qtt_mb     = round_down_pow2_size(qtt_raw);
}

void octopus_uci_options_init_defaults(void) {
    g_uci_options.hash_size_mb = 32;
    g_uci_options.num_threads = 16;
    g_uci_options.own_book = true;
    g_uci_options.book_depth = 30;
    g_uci_options.ponder = true;
    g_uci_options.uci_chess960 = false;
    g_uci_options.move_overhead = 10;
    g_uci_options.syzygy_path[0] = '\0';
    g_uci_options.nnue_file_path[0] = '\0';
}

void octopus_uci_print_options(void) {
    literals_print_str(STR_OPTION_HASH);
    literals_print_str(STR_OPTION_THREADS);
    literals_print_str(STR_OPTION_SYZYGY_PATH);
    literals_print_str(STR_OPTION_OWN_BOOK);
    literals_print_str(STR_OPTION_BOOK_DEPTH);
    literals_print_str(STR_OPTION_PONDER);
    literals_print_str(STR_OPTION_UCI_CHESS960);
    literals_print_str(STR_OPTION_MOVE_OVERHEAD);
    literals_print_str(STR_OPTION_NNUE_FILE);
}

void octopus_uci_cmd_setoption(const char* args_str) {
    if (!args_str || strlen(args_str) == 0) {
        octopus_uci_print_unknown_param("setoption");
        return;
    }

    /* Make writable local copy of args_str to guarantee const-safety and prevent SIGSEGV on string literals */
    char args_copy[1024];
    strncpy(args_copy, args_str, sizeof(args_copy) - 1);
    args_copy[sizeof(args_copy) - 1] = '\0';

    /* Expecting format: name <OptionName> [value <OptionValue>] */
    char* name_tok = strstr(args_copy, "name ");
    if (!name_tok) {
        octopus_uci_print_unknown_param(args_copy);
        return;
    }

    char* name_start = name_tok + 5;
    char* val_tok = strstr(name_start, " value ");

    char name_buf[128];
    char val_buf[256];
    name_buf[0] = '\0';
    val_buf[0] = '\0';

    if (val_tok) {
        size_t name_len = (size_t)(val_tok - name_start);
        if (name_len >= sizeof(name_buf)) name_len = sizeof(name_buf) - 1;
        strncpy(name_buf, name_start, name_len);
        name_buf[name_len] = '\0';
        strncpy(val_buf, val_tok + 7, sizeof(val_buf) - 1);
        val_buf[sizeof(val_buf) - 1] = '\0';
    } else {
        strncpy(name_buf, name_start, sizeof(name_buf) - 1);
        name_buf[sizeof(name_buf) - 1] = '\0';
    }

    /* Trim trailing spaces from name_buf */
    size_t len = strlen(name_buf);
    while (len > 0 && (name_buf[len - 1] == ' ' || name_buf[len - 1] == '\t' || name_buf[len - 1] == '\r' || name_buf[len - 1] == '\n')) {
        name_buf[--len] = '\0';
    }

    /* Update matched engine options using POSIX strcasecmp */
    if (strcasecmp(name_buf, "Hash") == 0) {
        int h = atoi(val_buf);
        if (h >= 1 && h <= 131072) {
            uci_state_t* state = octopus_uci_get_state();
            if (state->is_searching) {
                return;
            }

            if (g_uci_options.hash_size_mb != (uint32_t)h) {
                g_uci_options.hash_size_mb = (uint32_t)h;
                size_t main_tt_mb = 0;
                size_t qtt_mb = 0;
                octopus_uci_calc_hash_budgets(g_uci_options.hash_size_mb, &main_tt_mb, &qtt_mb);

                octopssp_tt_init(main_tt_mb);
                octopssp_qtt_init(qtt_mb);
            }
        } else {
            octopus_uci_print_unknown_param(val_buf[0] != '\0' ? val_buf : name_buf);
        }
    } else if (strcasecmp(name_buf, "Threads") == 0) {
        int t = atoi(val_buf);
        if (t >= 1 && t <= 128) {
            uci_state_t* state = octopus_uci_get_state();
            if (state->is_searching) {
                return;
            }
            g_uci_options.num_threads = (uint32_t)t;
            octopssp_smp_init((uint32_t)t);
        } else {
            octopus_uci_print_unknown_param(val_buf[0] != '\0' ? val_buf : name_buf);
        }
    } else if (strcasecmp(name_buf, "OwnBook") == 0) {
        if (strcasecmp(val_buf, "true") == 0 || strcmp(val_buf, "1") == 0) {
            g_uci_options.own_book = true;
        } else if (strcasecmp(val_buf, "false") == 0 || strcmp(val_buf, "0") == 0) {
            g_uci_options.own_book = false;
        } else {
            octopus_uci_print_unknown_param(val_buf[0] != '\0' ? val_buf : name_buf);
        }
    } else if (strcasecmp(name_buf, "BookDepth") == 0) {
        int d = atoi(val_buf);
        if (d >= 1 && d <= 100) {
            g_uci_options.book_depth = (uint32_t)d;
        } else {
            octopus_uci_print_unknown_param(val_buf[0] != '\0' ? val_buf : name_buf);
        }
    } else if (strcasecmp(name_buf, "Ponder") == 0) {
        if (strcasecmp(val_buf, "true") == 0 || strcmp(val_buf, "1") == 0) {
            g_uci_options.ponder = true;
        } else if (strcasecmp(val_buf, "false") == 0 || strcmp(val_buf, "0") == 0) {
            g_uci_options.ponder = false;
        } else {
            octopus_uci_print_unknown_param(val_buf[0] != '\0' ? val_buf : name_buf);
        }
    } else if (strcasecmp(name_buf, "UCI_Chess960") == 0) {
        if (strcasecmp(val_buf, "true") == 0 || strcmp(val_buf, "1") == 0) {
            g_uci_options.uci_chess960 = true;
        } else if (strcasecmp(val_buf, "false") == 0 || strcmp(val_buf, "0") == 0) {
            g_uci_options.uci_chess960 = false;
        } else {
            octopus_uci_print_unknown_param(val_buf[0] != '\0' ? val_buf : name_buf);
        }
    } else if (strcasecmp(name_buf, "Move Overhead") == 0 || strcasecmp(name_buf, "MoveOverhead") == 0) {
        int mo = atoi(val_buf);
        if (mo >= 0 && mo <= 5000) {
            g_uci_options.move_overhead = (uint32_t)mo;
        } else {
            octopus_uci_print_unknown_param(val_buf[0] != '\0' ? val_buf : name_buf);
        }
    } else if (strcasecmp(name_buf, "SyzygyPath") == 0) {
        strncpy(g_uci_options.syzygy_path, val_buf, sizeof(g_uci_options.syzygy_path) - 1);
        g_uci_options.syzygy_path[sizeof(g_uci_options.syzygy_path) - 1] = '\0';
    } else if (strcasecmp(name_buf, "NNUEFile") == 0 || strcasecmp(name_buf, "EvalFile") == 0 || strcasecmp(name_buf, "EvalWeights") == 0) {
        strncpy(g_uci_options.nnue_file_path, val_buf, sizeof(g_uci_options.nnue_file_path) - 1);
        g_uci_options.nnue_file_path[sizeof(g_uci_options.nnue_file_path) - 1] = '\0';
        octopus_nnuefile_load(g_uci_options.nnue_file_path, true);
    } else {
        octopus_uci_print_unknown_param(name_buf);
    }
}
