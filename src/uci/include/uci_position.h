/* =========================================================================
 * src/uci/uci_position.h - Layer 7-a: Position Management & FEN Subsystem
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_UCI_POSITION_H
#define OCTOPUS_UCI_POSITION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "types.h"
#include "chess.h"
#include "state_info.h"
#include "nnue.h"
#include "zobrist.h"

/* Standard Chess Startpos FEN String Literal */
#define OCTOPUS_STARTPOS_FEN "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

/* Parses standard FEN string into board_t and state_info_t substrates */
bool octopus_fen_parse(const char* fen_str, board_t* brd, state_info_t* st);

/* Exports current board_t and state_info_t parameters to standard FEN string */
void octopus_fen_export(const board_t* brd, const state_info_t* st, char* out_buf, size_t buf_len);

/* Recalculates full 792-key Zobrist hash signature from scratch */
uint64_t octopus_zobrist_calculate(const board_t* brd, const state_info_t* st);

/* Processes UCI 'position' command token stream (const-safe) */
void octopus_uci_cmd_position(const char* args_str);

/* Processes FEN text dataset file and populates evaluation diagnostics */
bool octopus_load_dataset_fen(const char* dataset_path, uint64_t max_positions, nnue_diag_stats_t* out_stats);

/* Processes binary binpack dataset file and populates evaluation diagnostics */
bool octopus_load_binpack(const char* binpack_path, uint64_t max_positions, nnue_diag_stats_t* out_stats);

#endif /* OCTOPUS_UCI_POSITION_H */
