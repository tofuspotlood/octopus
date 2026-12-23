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

/* Standard Chess Startpos FEN String Literal */
#define OCTOPUS_STARTPOS_FEN "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

/* Castling Rights Bitfield Masks */
#define CASTLE_WK_MASK 1U
#define CASTLE_WQ_MASK 2U
#define CASTLE_BK_MASK 4U
#define CASTLE_BQ_MASK 8U

/* Parses standard FEN string into board_t and state_info_t substrates */
bool octopus_fen_parse(const char* fen_str, board_t* brd, state_info_t* st);

/* Exports current board_t and state_info_t parameters to standard FEN string */
void octopus_fen_export(const board_t* brd, const state_info_t* st, char* out_buf, size_t buf_len);

/* Recalculates full 792-key Zobrist hash signature from scratch */
uint64_t octopus_zobrist_calculate(const board_t* brd, const state_info_t* st);

/* Processes UCI 'position' command token stream (const-safe) */
void octopus_uci_cmd_position(const char* args_str);

#endif /* OCTOPUS_UCI_POSITION_H */
