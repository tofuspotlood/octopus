/* =========================================================================
 * src/uci/uci_display.c - Layer 7-a: Board Visualizer & Diagnostic Implementation
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include "uci_display.h"
#include "uci_position.h"
#include "literals.h"
#include <stdio.h>

void octopus_uci_cmd_display(const board_t* brd, const state_info_t* st) {
    if (!brd || !st) return;

    static const char piece_chars[7][2] = {
        {'.', '.'}, {'P', 'p'}, {'N', 'n'}, {'B', 'b'}, {'R', 'r'}, {'Q', 'q'}, {'K', 'k'}
    };

    printf("\n +---+---+---+---+---+---+---+---+\n");
    for (int rank = 7; rank >= 0; --rank) {
        printf("%d|", rank + 1);
        for (int file = 0; file < 8; ++file) {
            square_t sq = (square_t)(rank * 8 + file);
            bitboard_t mask = 1ULL << sq;
            char ch = '.';

            if (brd->all_pieces & mask) {
                piece_type_t pc = PIECE_TYPE_NONE;
                color_t col = COLOR_WHITE;
                if (brd->all_pieces_white & mask) {
                    col = COLOR_WHITE;
                    if (brd->pawns_white & mask) pc = PIECE_TYPE_PAWN;
                    else if (brd->knights_white & mask) pc = PIECE_TYPE_KNIGHT;
                    else if (brd->bishops_white & mask) pc = PIECE_TYPE_BISHOP;
                    else if (brd->rooks_white & mask) pc = PIECE_TYPE_ROOK;
                    else if (brd->queens_white & mask) pc = PIECE_TYPE_QUEEN;
                    else if (brd->king_white & mask) pc = PIECE_TYPE_KING;
                } else {
                    col = COLOR_BLACK;
                    if (brd->pawns_black & mask) pc = PIECE_TYPE_PAWN;
                    else if (brd->knights_black & mask) pc = PIECE_TYPE_KNIGHT;
                    else if (brd->bishops_black & mask) pc = PIECE_TYPE_BISHOP;
                    else if (brd->rooks_black & mask) pc = PIECE_TYPE_ROOK;
                    else if (brd->queens_black & mask) pc = PIECE_TYPE_QUEEN;
                    else if (brd->king_black & mask) pc = PIECE_TYPE_KING;
                }
                ch = piece_chars[pc][col];
            }
            printf(" %c |", ch);
        }
        printf("\n +---+---+---+---+---+---+---+---+\n");
    }
    printf("   a   b   c   d   e   f   g   h\n\n");

    char fen_buf[512];
    octopus_board_get_fen(brd, st, fen_buf, sizeof(fen_buf));

    color_t active_side = (st->game_ply % 2 == 1) ? COLOR_BLACK : COLOR_WHITE;
    bool valid = octopus_board_check(brd);

    printf(" FEN         : %s\n", fen_buf);
    printf(" Key         : 0x%016llX\n", (unsigned long long)st->zobrist);
    printf(" Active Side : %s\n", (active_side == COLOR_BLACK) ? "Black" : "White");
    printf(" Halfmove Clk: %u\n", st->halfmove_clock);
    printf(" Game Ply    : %u\n", st->game_ply);
    printf(" Board Integrity Status: %s\n\n", valid ? "VALID (PASS)" : "INVALID (FAIL)");
}
