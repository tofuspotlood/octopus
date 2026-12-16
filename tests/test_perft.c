/* =========================================================================
 * tests/test_perft.c - Layer 4C: Multi-Depth Perft Verification Suite & Divide-and-Conquer
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "types.h"
#include "bitboards.h"
#include "state_info.h"
#include "movegens.h"
#include "moves.h"
#include "chess.h"

static int tests_run = 0;
static int tests_passed = 0;
static uint64_t total_nodes_all_tests = 0ULL;

#define ASSERT_PERFT(expected, actual, name) \
    do { \
        tests_run++; \
        uint64_t _act = (actual); \
        total_nodes_all_tests += _act; \
        if ((expected) == _act) { \
            tests_passed++; \
            printf("[PASS] %-35s: %12llu nodes\n", name, (unsigned long long)_act); \
        } else { \
            printf("[FAIL] %-35s: Expected %12llu, got %12llu (line %d)\n", \
                   name, (unsigned long long)(expected), (unsigned long long)_act, __LINE__); \
        } \
    } while (0)

/* Helper: Recompute attack bitboards, pin masks, pin rays, and checker masks at node entry */
static inline void octopssp_update_node_state(board_t* brd, state_info_t* st, color_t active_color) {
    if (!brd || !st) return;

    /* 1. Synchronize attack bitboards for both colors */
    octopus_board_update_attacks(brd, COLOR_WHITE);
    octopus_board_update_attacks(brd, COLOR_BLACK);

    /* 2. Synchronize active color pin masks and pin rays */
    octopus_board_update_pins(brd, active_color);
    st->pinned_pieces = brd->pinned_pieces;
    for (int i = 0; i < 64; i++) {
        st->pin_ray[i] = brd->pin_ray[i];
    }

    /* 3. Calculate active checkers bitmask attacking friendly King */
    bitboard_t king_bb = (active_color == COLOR_WHITE) ? brd->king_white : brd->king_black;
    if (!king_bb) {
        st->checkers = 0ULL;
        return;
    }

    uint32_t king_sq = (uint32_t)octopssp_tzcnt_u64(king_bb);
    bitboard_t checkers = 0ULL;

    if (active_color == COLOR_WHITE) {
        checkers |= (pawn_attacks_white[king_sq] & brd->pawns_black);
        checkers |= (knight_attacks[king_sq] & brd->knights_black);
        checkers |= (bishop_attacks(king_sq, brd) & (brd->bishops_black | brd->queens_black));
        checkers |= (rook_attacks(king_sq, brd) & (brd->rooks_black | brd->queens_black));
    } else {
        checkers |= (pawn_attacks_black[king_sq] & brd->pawns_white);
        checkers |= (knight_attacks[king_sq] & brd->knights_white);
        checkers |= (bishop_attacks(king_sq, brd) & (brd->bishops_white | brd->queens_white));
        checkers |= (rook_attacks(king_sq, brd) & (brd->rooks_white | brd->queens_white));
    }

    st->checkers = checkers;
}

/* Recursive Depth-First Perft Traversal Engine */
static uint64_t perft_driver(board_t* brd, state_info_t* st, int depth, color_t active_color) {
    if (depth <= 0) return 1ULL;

    octopssp_update_node_state(brd, st, active_color);

    move_picker_t picker;
    if (active_color == COLOR_WHITE) {
        octopssp_prep_stage2_movegens_white(&picker, brd, MOVE_NONE);
    } else {
        octopssp_prep_stage2_movegens_black(&picker, brd, MOVE_NONE);
    }

    uint64_t nodes = 0ULL;

    while (1) {
        uint16_t move;
        if (active_color == COLOR_WHITE) {
            move = octopssp_get_next_move_white(&picker, brd, st);
        } else {
            move = octopssp_get_next_move_black(&picker, brd, st);
        }

        if (move == MOVE_NONE) {
            if (picker.stage == 2) {
                octopssp_prep_stage3_movegens(&picker, brd, MOVE_NONE);
                continue;
            }
            break;
        }

        /* Fast Pin Legality Guard */
        bool in_check;
        if (active_color == COLOR_WHITE) {
            in_check = octopssp_leaves_king_in_check_white(brd, move, st);
        } else {
            in_check = octopssp_leaves_king_in_check_black(brd, move, st);
        }

        if (in_check) continue;

        if (depth == 1) {
            nodes++;
            continue;
        }

        state_info_t child_st;
        color_t next_color = (active_color == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;

        if (active_color == COLOR_WHITE) {
            octopssp_make_move_white(brd, move, &child_st, st);
            nodes += perft_driver(brd, &child_st, depth - 1, next_color);
            octopssp_unmake_move_white(brd, move, &child_st);
        } else {
            octopssp_make_move_black(brd, move, &child_st, st);
            nodes += perft_driver(brd, &child_st, depth - 1, next_color);
            octopssp_unmake_move_black(brd, move, &child_st);
        }
    }

    return nodes;
}

/* Divide-and-Conquer Perft Breakdown: Prints per-move sub-tree node counts at root */
static uint64_t perft_divide(board_t* brd, state_info_t* st, int depth, color_t active_color) {
    if (depth <= 0) return 1ULL;

    octopssp_update_node_state(brd, st, active_color);

    move_picker_t picker;
    if (active_color == COLOR_WHITE) {
        octopssp_prep_stage2_movegens_white(&picker, brd, MOVE_NONE);
    } else {
        octopssp_prep_stage2_movegens_black(&picker, brd, MOVE_NONE);
    }

    uint64_t total_nodes = 0ULL;
    int move_count = 0;

    printf("\n  >>> Divide-and-Conquer Breakdown (Depth %d) <<<\n", depth);

    while (1) {
        uint16_t move;
        if (active_color == COLOR_WHITE) {
            move = octopssp_get_next_move_white(&picker, brd, st);
        } else {
            move = octopssp_get_next_move_black(&picker, brd, st);
        }

        if (move == MOVE_NONE) {
            if (picker.stage == 2) {
                octopssp_prep_stage3_movegens(&picker, brd, MOVE_NONE);
                continue;
            }
            break;
        }

        bool in_check = (active_color == COLOR_WHITE)
            ? octopssp_leaves_king_in_check_white(brd, move, st)
            : octopssp_leaves_king_in_check_black(brd, move, st);

        if (in_check) continue;

        move_count++;

        square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
        square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
        uint8_t flags    = UNPACK_MOVE_FLAGS(move);

        char from_str[3] = { (char)('a' + (from_sq % 8)), (char)('1' + (from_sq / 8)), '\0' };
        char to_str[3]   = { (char)('a' + (to_sq % 8)), (char)('1' + (to_sq / 8)), '\0' };
        char promo_char = '\0';
        if (flags == FLAG_PROMOTION_QUEEN) promo_char = 'q';
        else if (flags == FLAG_PROMOTION_ROOK) promo_char = 'r';
        else if (flags == FLAG_PROMOTION_BISHOP) promo_char = 'b';
        else if (flags == FLAG_PROMOTION_KNIGHT) promo_char = 'n';

        uint64_t child_nodes = 0ULL;
        if (depth == 1) {
            child_nodes = 1ULL;
        } else {
            state_info_t child_st;
            color_t next_color = (active_color == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;

            if (active_color == COLOR_WHITE) {
                octopssp_make_move_white(brd, move, &child_st, st);
                child_nodes = perft_driver(brd, &child_st, depth - 1, next_color);
                octopssp_unmake_move_white(brd, move, &child_st);
            } else {
                octopssp_make_move_black(brd, move, &child_st, st);
                child_nodes = perft_driver(brd, &child_st, depth - 1, next_color);
                octopssp_unmake_move_black(brd, move, &child_st);
            }
        }

        total_nodes += child_nodes;
        if (promo_char) {
            printf("    %s%s%c : %llu\n", from_str, to_str, promo_char, (unsigned long long)child_nodes);
        } else {
            printf("    %s%s   : %llu\n", from_str, to_str, (unsigned long long)child_nodes);
        }
    }

    printf("  Total Root Moves: %d | Total Sub-Tree Nodes: %llu\n\n", move_count, (unsigned long long)total_nodes);
    return total_nodes;
}

/* FEN Parser Helper */
static void setup_fen(board_t* brd, state_info_t* st, const char* fen, color_t* active_color) {
    octopus_board_clear(brd);
    octopssp_state_init(st);

    const char* p = fen;
    int rank = 7;
    int file = 0;

    /* 1. Piece Placement */
    while (*p && *p != ' ') {
        if (*p == '/') {
            rank--;
            file = 0;
        } else if (*p >= '1' && *p <= '8') {
            file += (*p - '0');
        } else {
            square_t sq = (square_t)(rank * 8 + file);
            color_t c = (*p >= 'a' && *p <= 'z') ? COLOR_BLACK : COLOR_WHITE;
            char char_lower = (*p >= 'a' && *p <= 'z') ? *p : (char)(*p + 32);
            piece_type_t pt = PIECE_TYPE_NONE;
            switch (char_lower) {
                case 'p': pt = PIECE_TYPE_PAWN; break;
                case 'n': pt = PIECE_TYPE_KNIGHT; break;
                case 'b': pt = PIECE_TYPE_BISHOP; break;
                case 'r': pt = PIECE_TYPE_ROOK; break;
                case 'q': pt = PIECE_TYPE_QUEEN; break;
                case 'k': pt = PIECE_TYPE_KING; break;
            }
            if (pt != PIECE_TYPE_NONE) {
                octopus_board_set_piece(brd, sq, pt, c);
            }
            file++;
        }
        p++;
    }

    if (*p == ' ') p++;

    /* 2. Active Color */
    if (*p == 'w') {
        *active_color = COLOR_WHITE;
    } else if (*p == 'b') {
        *active_color = COLOR_BLACK;
    }
    p++;
    if (*p == ' ') p++;

    /* 3. Castling Rights */
    st->castling_rights = 0;
    while (*p && *p != ' ') {
        if (*p == 'K') st->castling_rights |= 0x01;
        else if (*p == 'Q') st->castling_rights |= 0x02;
        else if (*p == 'k') st->castling_rights |= 0x04;
        else if (*p == 'q') st->castling_rights |= 0x08;
        p++;
    }
    if (*p == ' ') p++;

    /* 4. En Passant Square */
    st->en_passant_sq = SQ_NONE;
    if (*p >= 'a' && *p <= 'h') {
        int ep_file = *p - 'a';
        p++;
        if (*p >= '1' && *p <= '8') {
            int ep_rank = *p - '1';
            st->en_passant_sq = (square_t)(ep_rank * 8 + ep_file);
            p++;
        }
    }
}

/* Benchmark 1: Standard Start Position */
static void test_perft_startpos(void) {
    printf("\n--- Perft Benchmark 1: Standard Start Position ---\n");
    board_t brd;
    state_info_t st;
    color_t active_color;
    setup_fen(&brd, &st, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", &active_color);

    ASSERT_PERFT(20ULL, perft_driver(&brd, &st, 1, active_color), "Startpos Depth 1");

    /* Print divide breakdown for Depth 2 to isolate branch divergence */
    perft_divide(&brd, &st, 2, active_color);

    ASSERT_PERFT(400ULL, perft_driver(&brd, &st, 2, active_color), "Startpos Depth 2");
    ASSERT_PERFT(8902ULL, perft_driver(&brd, &st, 3, active_color), "Startpos Depth 3");
    ASSERT_PERFT(197281ULL, perft_driver(&brd, &st, 4, active_color), "Startpos Depth 4");
    ASSERT_PERFT(4865609ULL, perft_driver(&brd, &st, 5, active_color), "Startpos Depth 5");
}

/* Benchmark 2: Kiwetech Position */
static void test_perft_kiwetech(void) {
    printf("\n--- Perft Benchmark 2: Kiwetech Position ---\n");
    board_t brd;
    state_info_t st;
    color_t active_color;
    setup_fen(&brd, &st, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", &active_color);

    ASSERT_PERFT(48ULL, perft_driver(&brd, &st, 1, active_color), "Kiwetech Depth 1");

    /* Print divide breakdown for Depth 2 if needed */
    perft_divide(&brd, &st, 4, active_color);

    ASSERT_PERFT(2039ULL, perft_driver(&brd, &st, 2, active_color), "Kiwetech Depth 2");
    ASSERT_PERFT(97862ULL, perft_driver(&brd, &st, 3, active_color), "Kiwetech Depth 3");
    ASSERT_PERFT(4085601ULL, perft_driver(&brd, &st, 4, active_color), "Kiwetech Depth 4");
}

/* Benchmark 3: Position 3 (Pin & EP Stress) */
static void test_perft_pos3(void) {
    printf("\n--- Perft Benchmark 3: Position 3 (Pin & EP Stress) ---\n");
    board_t brd;
    state_info_t st;
    color_t active_color;
    setup_fen(&brd, &st, "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", &active_color);

    /* Print divide breakdown for Depth 1 to see the exact 16 moves vs 14 expected */
    perft_divide(&brd, &st, 1, active_color);

    ASSERT_PERFT(14ULL, perft_driver(&brd, &st, 1, active_color), "Position 3 Depth 1");
    ASSERT_PERFT(191ULL, perft_driver(&brd, &st, 2, active_color), "Position 3 Depth 2");
    ASSERT_PERFT(2812ULL, perft_driver(&brd, &st, 3, active_color), "Position 3 Depth 3");
    ASSERT_PERFT(43238ULL, perft_driver(&brd, &st, 4, active_color), "Position 3 Depth 4");
    ASSERT_PERFT(674624ULL, perft_driver(&brd, &st, 5, active_color), "Position 3 Depth 5");
}

/* Benchmark 4: Position 4 (Promotions & Castling) */
static void test_perft_pos4(void) {
    printf("\n--- Perft Benchmark 4: Position 4 (Promotions & Castling) ---\n");
    board_t brd;
    state_info_t st;
    color_t active_color;
    setup_fen(&brd, &st, "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", &active_color);

    /* Print divide breakdown for Depth 1 to see the exact 5 moves vs 6 expected */
    perft_divide(&brd, &st, 1, active_color);

    ASSERT_PERFT(6ULL, perft_driver(&brd, &st, 1, active_color), "Position 4 Depth 1");
    ASSERT_PERFT(264ULL, perft_driver(&brd, &st, 2, active_color), "Position 4 Depth 2");
    ASSERT_PERFT(9467ULL, perft_driver(&brd, &st, 3, active_color), "Position 4 Depth 3");
    ASSERT_PERFT(422333ULL, perft_driver(&brd, &st, 4, active_color), "Position 4 Depth 4");
}

int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Kernel: Multi-Depth Perft Verification    \n");
    printf("=====================================================\n");

    octopssp_init_bitboards();

    clock_t start = clock();
    test_perft_startpos();
    test_perft_kiwetech();
    test_perft_pos3();
    test_perft_pos4();
    clock_t end = clock();

    double elapsed = (double)(end - start) / CLOCKS_PER_SEC;
    double nps = (elapsed > 0.0) ? ((double)total_nodes_all_tests / elapsed) : 0.0;
    double mnps = nps / 1000000.0;

    printf("\n=====================================================\n");
    printf("  Total Nodes Traversed : %llu\n", (unsigned long long)total_nodes_all_tests);
    printf("  Total Elapsed Time    : %.4f s\n", elapsed);
    printf("  Raw Throughput        : %.2f MNPS (%.0f NPS)\n", mnps, nps);
    printf("-----------------------------------------------------\n");
    printf("  Results: %d / %d tests passed (%s)\n", 
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? 0 : 1;
}
