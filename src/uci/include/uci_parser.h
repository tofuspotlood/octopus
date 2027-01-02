/* =========================================================================
 * src/uci/uci_parser.h - Layer 7-a: UCI Command Table & Parser Interface
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_UCI_PARSER_H
#define OCTOPUS_UCI_PARSER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Command handler callback signature */
typedef void (*uci_cmd_handler_t)(const char* args);

#include "uci_handlers.h"

/* Structure holding parsed UCI 'go' parameters */
typedef struct {
    int64_t  wtime;
    int64_t  btime;
    int64_t  winc;
    int64_t  binc;
    int32_t  movestogo;
    int32_t  depth;
    uint64_t nodes;
    int64_t  movetime;
    bool     infinite;
    bool     ponder;
} uci_go_params_t;

/* Match modes for command line processing */
typedef enum {
    UCI_MATCH_EXACT,      /* Exact string comparison (e.g., 'uci', 'quit', 'exit') */
    UCI_MATCH_NO_ARGS,    /* Prefix match forbidding extra arguments (e.g., 'isready', 'stop', 'ucinewgame', 'd', 'display') */
    UCI_MATCH_WITH_ARGS   /* Prefix match passing remaining argument string (e.g., 'position', 'go', 'setoption') */
} uci_match_type_t;

/* Master X-Macro Command Table Definition */
#define UCI_COMMAND_TABLE(X) \
    /* Enum ID                 String       Match Mode           Allow Pre-HS  Handler Callback */ \
    X(UCI_CMD_UCI,             "uci",       UCI_MATCH_EXACT,     true,         octopus_uci_handler_uci) \
    X(UCI_CMD_QUIT,            "quit",      UCI_MATCH_EXACT,     true,         octopus_uci_handler_quit) \
    X(UCI_CMD_EXIT,            "exit",      UCI_MATCH_EXACT,     true,         octopus_uci_handler_quit) \
    X(UCI_CMD_ISREADY,         "isready",   UCI_MATCH_NO_ARGS,   false,        octopus_uci_handler_isready) \
    X(UCI_CMD_SETOPTION,       "setoption", UCI_MATCH_WITH_ARGS, false,        octopus_uci_handler_setoption) \
    X(UCI_CMD_POSITION,        "position",  UCI_MATCH_WITH_ARGS, false,        octopus_uci_handler_position) \
    X(UCI_CMD_GO,              "go",        UCI_MATCH_WITH_ARGS, false,        octopus_uci_handler_go) \
    X(UCI_CMD_STOP,            "stop",      UCI_MATCH_NO_ARGS,   false,        octopus_uci_handler_stop) \
    X(UCI_CMD_PONDERHIT,       "ponderhit", UCI_MATCH_NO_ARGS,   false,        octopus_uci_handler_ponderhit) \
    X(UCI_CMD_DISPLAY,         "display",   UCI_MATCH_NO_ARGS,   false,        octopus_uci_handler_display) \
    X(UCI_CMD_DISPLAY_SHORT,   "d",         UCI_MATCH_NO_ARGS,   false,        octopus_uci_handler_display) \
    X(UCI_CMD_UCINEWGAME,      "ucinewgame",UCI_MATCH_NO_ARGS,   false,        octopus_uci_handler_ucinewgame)

/* Auto-generate command enum IDs */
typedef enum {
#define DEFINE_UCI_CMD_ENUM(id, name, mode, pre_hs, handler) id,
    UCI_COMMAND_TABLE(DEFINE_UCI_CMD_ENUM)
#undef DEFINE_UCI_CMD_ENUM
    UCI_CMD_COUNT
} uci_cmd_id_t;

/* Command dispatch table entry structure */
typedef struct {
    uci_cmd_id_t       id;
    const char*        name;
    size_t             name_len;
    uci_match_type_t   match_mode;
    bool               allow_pre_handshake;
    uci_cmd_handler_t  handler;
} uci_cmd_entry_t;

/* Central parsing entry points */
void octopus_uci_parse_line(const char* line_buf);
void octopus_uci_parse_go_params(const char* args, uci_go_params_t* params);

#endif /* OCTOPUS_UCI_PARSER_H */
