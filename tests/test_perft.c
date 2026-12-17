/* =========================================================================
 * tests/test_perft.c - Layer 4C: Multi-Depth Perft Verification Suite & Stateful Invariants
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <assert.h>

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

/* ========================================================================= */
/* Diagnostic Feature 1: Root Node Bitfield State Printing                  */
/* ========================================================================= */

static void print_bitboard_ascii(const char* label, bitboard_t bb) {
    printf("--- Bitboard Visualizer: %s (0x%016llX) ---\n", label, (unsigned long long)bb);
    for (int r = 7; r >= 0; r--) {
        printf("  %d | ", r + 1);
        for (int f = 0; f < 8; f++) {
            int sq = r * 8 + f;
            printf("%c ", (bb & (1ULL << sq)) ? '1' : '.');
        }
        printf("\n");
    }
    printf("      ----------------\n");
    printf("      a b c d e f g h\n\n");
}

static void octopssp_dump_root_bitfield_state(const board_t* brd, const state_info_t* st, color_t active_color, const char* pos_name) {
    printf("\n=====================================================\n");
    printf("  ROOT BITFIELD DIAGNOSTIC DUMP: %s\n", pos_name);
    printf("  Active Color: %s\n", (active_color == COLOR_WHITE) ? "WHITE" : "BLACK");
    printf("=====================================================\n");
    printf("  all_pieces       : 0x%016llX\n", (unsigned long long)brd->all_pieces);
    printf("  all_pieces_white : 0x%016llX\n", (unsigned long long)brd->all_pieces_white);
    printf("  all_pieces_black : 0x%016llX\n", (unsigned long long)brd->all_pieces_black);
    printf("  pawns_white      : 0x%016llX\n", (unsigned long long)brd->pawns_white);
    printf("  pawns_black      : 0x%016llX\n", (unsigned long long)brd->pawns_black);
    printf("  all_attacks_white: 0x%016llX\n", (unsigned long long)brd->all_attacks_white);
    printf("  all_attacks_black: 0x%016llX\n", (unsigned long long)brd->all_attacks_black);
    printf("  pinned_pieces    : 0x%016llX\n", (unsigned long long)brd->pinned_pieces);
    printf("  st->checkers     : 0x%016llX\n", (unsigned long long)st->checkers);
    printf("=====================================================\n");

    print_bitboard_ascii("White Attack Coverage (all_attacks_white)", brd->all_attacks_white);
    print_bitboard_ascii("Black Attack Coverage (all_attacks_black)", brd->all_attacks_black);
}

/* ========================================================================= */
/* Diagnostic Feature 2: Stateful Invariant Verification Guard              */
/* ========================================================================= */

static void octopssp_assert_board_invariants(const board_t* brd, const state_info_t* st, const char* location) {
    if (!brd || !st) return;

    if (!octopus_board_check(brd)) {
        fprintf(stderr, "\n[STATE CORRUPTION FATAL at %s]\n", location);

        bitboard_t calc_white = brd->pawns_white | brd->knights_white | brd->bishops_white |
                                brd->rooks_white | brd->queens_white | brd->king_white;
        bitboard_t calc_black = brd->pawns_black | brd->knights_black | brd->bishops_black |
                                brd->rooks_black | brd->queens_black | brd->king_black;
        if (brd->all_pieces_white != calc_white)
            fprintf(stderr, "  all_pieces_white desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)brd->all_pieces_white, (unsigned long long)calc_white);
        if (brd->all_pieces_black != calc_black)
            fprintf(stderr, "  all_pieces_black desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)brd->all_pieces_black, (unsigned long long)calc_black);
        if (brd->all_pieces != (calc_white | calc_black))
            fprintf(stderr, "  all_pieces union desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)brd->all_pieces, (unsigned long long)(calc_white | calc_black));
        if ((calc_white & calc_black) != 0ULL)
            fprintf(stderr, "  Color occupancy overlap: 0x%016llX\n", (unsigned long long)(calc_white & calc_black));

        bitboard_t calc_file = 0ULL, calc_a1h8 = 0ULL, calc_a8h1 = 0ULL;
        for (int s = 0; s < 64; s++) {
            if (brd->all_pieces & (1ULL << s)) {
                calc_file |= file_lomask[s];
                calc_a1h8 |= a1h8_lomask[s];
                calc_a8h1 |= a8h1_lomask[s];
            }
        }
        if (brd->file_pieces != calc_file)
            fprintf(stderr, "  file_pieces desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)brd->file_pieces, (unsigned long long)calc_file);
        if (brd->a1h8_pieces != calc_a1h8)
            fprintf(stderr, "  a1h8_pieces desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)brd->a1h8_pieces, (unsigned long long)calc_a1h8);
        if (brd->a8h1_pieces != calc_a8h1)
            fprintf(stderr, "  a8h1_pieces desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)brd->a8h1_pieces, (unsigned long long)calc_a8h1);

        board_t temp = *brd;
        octopus_board_update_attacks(&temp, COLOR_WHITE);
        octopus_board_update_attacks(&temp, COLOR_BLACK);
        if (brd->all_attacks_white != temp.all_attacks_white)
            fprintf(stderr, "  all_attacks_white desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)brd->all_attacks_white, (unsigned long long)temp.all_attacks_white);
        if (brd->all_attacks_black != temp.all_attacks_black)
            fprintf(stderr, "  all_attacks_black desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)brd->all_attacks_black, (unsigned long long)temp.all_attacks_black);

        board_t temp_pin = *brd;
        temp_pin.pinned_pieces = 0ULL;
        for (int s = 0; s < 64; s++) temp_pin.pin_ray[s] = 0ULL;
        octopus_board_update_pins(&temp_pin, COLOR_WHITE);
        octopus_board_update_pins(&temp_pin, COLOR_BLACK);
        if (brd->pinned_pieces != temp_pin.pinned_pieces)
            fprintf(stderr, "  pinned_pieces desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)brd->pinned_pieces, (unsigned long long)temp_pin.pinned_pieces);

        exit(1);
    }
}

/* Helper: Recompute attack bitboards, pin masks, pin rays, and checker masks at node entry */
static inline void octopssp_update_node_state(board_t* brd, state_info_t* st, color_t active_color) {
    if (!brd || !st) return;

    /* 1. Synchronize attack bitboards for both colors */
    octopus_board_update_attacks(brd, COLOR_WHITE);
    octopus_board_update_attacks(brd, COLOR_BLACK);

    /* 2. Synchronize pin masks and pin rays for both colors */
    octopus_board_update_pins(brd, COLOR_WHITE);
    octopus_board_update_pins(brd, COLOR_BLACK);

    st->pinned_pieces = (active_color == COLOR_WHITE)
        ? (brd->pinned_pieces & brd->all_pieces_white)
        : (brd->pinned_pieces & brd->all_pieces_black);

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

/* Recursive Depth-First Perft Traversal Engine with Invariant Assertions */
static uint64_t perft_driver(board_t* brd, state_info_t* st, int depth, color_t active_color) {
    if (depth <= 0) return 1ULL;

    octopssp_update_node_state(brd, st, active_color);
    octopssp_assert_board_invariants(brd, st, "perft_driver node_entry");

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
            octopssp_update_node_state(brd, &child_st, next_color);
            octopssp_assert_board_invariants(brd, &child_st, "post_make_move_white");

            nodes += perft_driver(brd, &child_st, depth - 1, next_color);

            octopssp_unmake_move_white(brd, move, &child_st);
            octopssp_update_node_state(brd, st, active_color);
            octopssp_assert_board_invariants(brd, st, "post_unmake_move_white");
        } else {
            octopssp_make_move_black(brd, move, &child_st, st);
            octopssp_update_node_state(brd, &child_st, next_color);
            octopssp_assert_board_invariants(brd, &child_st, "post_make_move_black");

            nodes += perft_driver(brd, &child_st, depth - 1, next_color);

            octopssp_unmake_move_black(brd, move, &child_st);
            octopssp_update_node_state(brd, st, active_color);
            octopssp_assert_board_invariants(brd, st, "post_unmake_move_black");
        }
    }

    return nodes;
}

/* Divide-and-Conquer Perft Breakdown */
static uint64_t perft_divide(board_t* brd, state_info_t* st, int depth, color_t active_color) {
    if (depth <= 0) return 1ULL;

    octopssp_update_node_state(brd, st, active_color);
    octopssp_assert_board_invariants(brd, st, "perft_divide node_entry");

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

    /* Synchronize attack bitboards and pins after FEN setup */
    octopssp_update_node_state(brd, st, *active_color);
}

/* Benchmark 1: Standard Start Position */
static void test_perft_startpos(void) {
    printf("\n--- Perft Benchmark 1: Standard Start Position ---\n");
    board_t brd;
    state_info_t st;
    color_t active_color;
    setup_fen(&brd, &st, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", &active_color);

    octopssp_dump_root_bitfield_state(&brd, &st, active_color, "Standard Startpos");

    ASSERT_PERFT(20ULL, perft_driver(&brd, &st, 1, active_color), "Startpos Depth 1");

    /* Print divide breakdown for Depth 4 to isolate sub-tree branch divergence */
    perft_divide(&brd, &st, 4, active_color);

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

    octopssp_dump_root_bitfield_state(&brd, &st, active_color, "Kiwetech Position");

    ASSERT_PERFT(48ULL, perft_driver(&brd, &st, 1, active_color), "Kiwetech Depth 1");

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

    octopssp_dump_root_bitfield_state(&brd, &st, active_color, "Position 3");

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

    octopssp_dump_root_bitfield_state(&brd, &st, active_color, "Position 4");

    perft_divide(&brd, &st, 1, active_color);

    ASSERT_PERFT(6ULL, perft_driver(&brd, &st, 1, active_color), "Position 4 Depth 1");
    ASSERT_PERFT(264ULL, perft_driver(&brd, &st, 2, active_color), "Position 4 Depth 2");
    ASSERT_PERFT(9467ULL, perft_driver(&brd, &st, 3, active_color), "Position 4 Depth 3");
    ASSERT_PERFT(422333ULL, perft_driver(&brd, &st, 4, active_color), "Position 4 Depth 4");
}

int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Kernel: Stateful Perft Verification v8     \n");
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
