/* ========================================================================= */
/* tests/test_perft.c - Layer 4C: Multi-Depth Perft Verification Suite      */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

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

#if defined(VERIFY_STATE)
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

static void octopssp_assert_board_invariants(const board_t* brd, const state_info_t* st, const char* location) {
    if (!brd || !st) return;

    board_t test_brd = *brd;
    octopus_board_update_attacks(&test_brd, COLOR_WHITE);
    octopus_board_update_attacks(&test_brd, COLOR_BLACK);
    octopus_board_update_pins(&test_brd, COLOR_WHITE);
    octopus_board_update_pins(&test_brd, COLOR_BLACK);

    if (!octopus_board_check(&test_brd)) {
        fprintf(stderr, "\n=====================================================\n");
        fprintf(stderr, "  [STATE CORRUPTION FATAL at %s]\n", location);
        fprintf(stderr, "=====================================================\n");

        bitboard_t calc_white = test_brd.pawns_white | test_brd.knights_white | test_brd.bishops_white |
                                test_brd.rooks_white | test_brd.queens_white | test_brd.king_white;
        bitboard_t calc_black = test_brd.pawns_black | test_brd.knights_black | test_brd.bishops_black |
                                test_brd.rooks_black | test_brd.queens_black | test_brd.king_black;
        if (test_brd.all_pieces_white != calc_white)
            fprintf(stderr, "  all_pieces_white desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)test_brd.all_pieces_white, (unsigned long long)calc_white);
        if (test_brd.all_pieces_black != calc_black)
            fprintf(stderr, "  all_pieces_black desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)test_brd.all_pieces_black, (unsigned long long)calc_black);
        if (test_brd.all_pieces != (calc_white | calc_black))
            fprintf(stderr, "  all_pieces union desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)test_brd.all_pieces, (unsigned long long)(calc_white | calc_black));
        if ((calc_white & calc_black) != 0ULL)
            fprintf(stderr, "  Color occupancy overlap: 0x%016llX\n", (unsigned long long)(calc_white & calc_black));

        bitboard_t pieces[12] = {
            test_brd.pawns_white, test_brd.knights_white, test_brd.bishops_white,
            test_brd.rooks_white, test_brd.queens_white,  test_brd.king_white,
            test_brd.pawns_black, test_brd.knights_black, test_brd.bishops_black,
            test_brd.rooks_black, test_brd.queens_black,  test_brd.king_black
        };
        const char* pnames[12] = {
            "pawns_white", "knights_white", "bishops_white", "rooks_white", "queens_white", "king_white",
            "pawns_black", "knights_black", "bishops_black", "rooks_black", "queens_black", "king_black"
        };
        bitboard_t acc = 0ULL;
        for (int i = 0; i < 12; i++) {
            if ((acc & pieces[i]) != 0ULL) {
                fprintf(stderr, "  Piece bitboard overlap on %s: 0x%016llX\n", pnames[i], (unsigned long long)(acc & pieces[i]));
            }
            acc |= pieces[i];
        }

        bitboard_t calc_file = 0ULL, calc_a1h8 = 0ULL, calc_a8h1 = 0ULL;
        for (int sq = 0; sq < 64; sq++) {
            if (test_brd.all_pieces & (1ULL << sq)) {
                calc_file |= file_lomask[sq];
                calc_a1h8 |= a1h8_lomask[sq];
                calc_a8h1 |= a8h1_lomask[sq];
            }
        }
        if (test_brd.file_pieces != calc_file)
            fprintf(stderr, "  file_pieces desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)test_brd.file_pieces, (unsigned long long)calc_file);
        if (test_brd.a1h8_pieces != calc_a1h8)
            fprintf(stderr, "  a1h8_pieces desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)test_brd.a1h8_pieces, (unsigned long long)calc_a1h8);
        if (test_brd.a8h1_pieces != calc_a8h1)
            fprintf(stderr, "  a8h1_pieces desync! Got 0x%016llX, Expected 0x%016llX\n", (unsigned long long)test_brd.a8h1_pieces, (unsigned long long)calc_a8h1);

        fflush(stderr);
        assert(false && "Stateful perft board invariant check failed!");
    }
}
#endif

static void setup_fen(board_t* brd, state_info_t* st, const char* fen, color_t* active_color) {
    if (!brd || !st || !fen) return;

    octopus_board_clear(brd);
    octopssp_state_init(st);

    const char* p = fen;
    int rank = 7;
    int file = 0;

    /* 1. Parse Piece Placement */
    while (*p && *p != ' ') {
        if (*p == '/') {
            rank--;
            file = 0;
        } else if (*p >= '1' && *p <= '8') {
            file += (*p - '0');
        } else {
            square_t sq = (square_t)(rank * 8 + file);
            piece_type_t pt = PIECE_TYPE_NONE;
            color_t c = (*p >= 'a' && *p <= 'z') ? COLOR_BLACK : COLOR_WHITE;
            char char_lower = (*p >= 'A' && *p <= 'Z') ? (char)(*p + 32) : *p;

            switch (char_lower) {
                case 'p': pt = PIECE_TYPE_PAWN; break;
                case 'n': pt = PIECE_TYPE_KNIGHT; break;
                case 'b': pt = PIECE_TYPE_BISHOP; break;
                case 'r': pt = PIECE_TYPE_ROOK; break;
                case 'q': pt = PIECE_TYPE_QUEEN; break;
                case 'k': pt = PIECE_TYPE_KING; break;
                default: break;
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
        if (active_color) *active_color = COLOR_WHITE;
        p++;
    } else if (*p == 'b') {
        if (active_color) *active_color = COLOR_BLACK;
        p++;
    }

    if (*p == ' ') p++;

    /* 3. Castling Rights */
    st->castling_rights = 0;
    while (*p && *p != ' ') {
        if (*p == 'K') st->castling_rights |= (1 << 0);
        else if (*p == 'Q') st->castling_rights |= (1 << 1);
        else if (*p == 'k') st->castling_rights |= (1 << 2);
        else if (*p == 'q') st->castling_rights |= (1 << 3);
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

    /* Initialize root attack bitboards for both colors once at FEN setup */
    octopus_board_update_attacks(brd, COLOR_WHITE);
    octopus_board_update_attacks(brd, COLOR_BLACK);
}

static void octopssp_prep_node_state(board_t* brd, state_info_t* st, color_t active_color) {
    if (!brd || !st) return;

    /* 1. Update pins ONLY for active side */
    brd->pinned_pieces = 0ULL;
    for (int i = 0; i < 64; i++) brd->pin_ray[i] = 0ULL;
    octopus_board_update_pins(brd, active_color);

    /* 2. Sync pinned_pieces and pin_ray to st frame */
    st->pinned_pieces = brd->pinned_pieces;
    for (int i = 0; i < 64; i++) {
        st->pin_ray[i] = brd->pin_ray[i];
    }

    /* 3. Calculate active checkers attacking active player's King */
    st->checkers = 0ULL;
    bitboard_t king_bb = (active_color == COLOR_WHITE) ? brd->king_white : brd->king_black;
    if (king_bb) {
        square_t king_sq = (square_t)octopssp_tzcnt_u64(king_bb);
        if (active_color == COLOR_WHITE) {
            st->checkers |= (pawn_attacks_white[king_sq] & brd->pawns_black);
            st->checkers |= (knight_attacks[king_sq] & brd->knights_black);
            st->checkers |= (bishop_attacks(king_sq, brd) & (brd->bishops_black | brd->queens_black));
            st->checkers |= (rook_attacks(king_sq, brd) & (brd->rooks_black | brd->queens_black));
        } else {
            st->checkers |= (pawn_attacks_black[king_sq] & brd->pawns_white);
            st->checkers |= (knight_attacks[king_sq] & brd->knights_white);
            st->checkers |= (bishop_attacks(king_sq, brd) & (brd->bishops_white | brd->queens_white));
            st->checkers |= (rook_attacks(king_sq, brd) & (brd->rooks_white | brd->queens_white));
        }
    }
}

/* Recursive Perft Driver with Pin & Check Legality Guard */
static uint64_t perft_driver(board_t* brd, state_info_t* st, int depth, color_t active_color) {
    if (depth <= 0) return 1ULL;

    octopssp_prep_node_state(brd, st, active_color);

    uint64_t nodes = 0ULL;
    move_picker_t picker;
    uint16_t move;

    if (active_color == COLOR_WHITE) {
        /* Stage 2: Tactical Moves */
        octopssp_prep_stage2_movegens_white(&picker, brd, st, MOVE_NONE);
        while ((move = octopssp_get_next_move_white(&picker, brd, st)) != MOVE_NONE) {
            if (octopssp_leaves_king_in_check_white(brd, move, st)) continue;

            state_info_t child_st;
            octopssp_make_move_white(brd, move, &child_st, st);
#if defined(VERIFY_STATE)
            octopssp_assert_board_invariants(brd, &child_st, "post-make_move_white");
#endif

            if (depth == 1) {
                nodes++;
            } else {
                nodes += perft_driver(brd, &child_st, depth - 1, COLOR_BLACK);
            }

            octopssp_unmake_move_white(brd, move, &child_st);
#if defined(VERIFY_STATE)
            octopssp_assert_board_invariants(brd, st, "post-unmake_move_white");
#endif
        }

        /* Stage 3: Quiet Moves */
        octopssp_prep_stage3_movegens_white(&picker, brd, st, MOVE_NONE);
        while ((move = octopssp_get_next_move_white(&picker, brd, st)) != MOVE_NONE) {
            if (octopssp_leaves_king_in_check_white(brd, move, st)) continue;

            state_info_t child_st;
            octopssp_make_move_white(brd, move, &child_st, st);
#if defined(VERIFY_STATE)
            octopssp_assert_board_invariants(brd, &child_st, "post-make_move_white");
#endif

            if (depth == 1) {
                nodes++;
            } else {
                nodes += perft_driver(brd, &child_st, depth - 1, COLOR_BLACK);
            }

            octopssp_unmake_move_white(brd, move, &child_st);
#if defined(VERIFY_STATE)
            octopssp_assert_board_invariants(brd, st, "post-unmake_move_white");
#endif
        }
    } else {
        /* Stage 2: Tactical Moves */
        octopssp_prep_stage2_movegens_black(&picker, brd, st, MOVE_NONE);
        while ((move = octopssp_get_next_move_black(&picker, brd, st)) != MOVE_NONE) {
            if (octopssp_leaves_king_in_check_black(brd, move, st)) continue;

            state_info_t child_st;
            octopssp_make_move_black(brd, move, &child_st, st);
#if defined(VERIFY_STATE)
            octopssp_assert_board_invariants(brd, &child_st, "post-make_move_black");
#endif

            if (depth == 1) {
                nodes++;
            } else {
                nodes += perft_driver(brd, &child_st, depth - 1, COLOR_WHITE);
            }

            octopssp_unmake_move_black(brd, move, &child_st);
#if defined(VERIFY_STATE)
            octopssp_assert_board_invariants(brd, st, "post-unmake_move_black");
#endif
        }

        /* Stage 3: Quiet Moves */
        octopssp_prep_stage3_movegens_black(&picker, brd, st, MOVE_NONE);
        while ((move = octopssp_get_next_move_black(&picker, brd, st)) != MOVE_NONE) {
            if (octopssp_leaves_king_in_check_black(brd, move, st)) continue;

            state_info_t child_st;
            octopssp_make_move_black(brd, move, &child_st, st);
#if defined(VERIFY_STATE)
            octopssp_assert_board_invariants(brd, &child_st, "post-make_move_black");
#endif

            if (depth == 1) {
                nodes++;
            } else {
                nodes += perft_driver(brd, &child_st, depth - 1, COLOR_WHITE);
            }

            octopssp_unmake_move_black(brd, move, &child_st);
#if defined(VERIFY_STATE)
            octopssp_assert_board_invariants(brd, st, "post-unmake_move_black");
#endif
        }
    }

    return nodes;
}

#if defined(VERIFY_STATE)
/* Divide-and-Conquer Perft Reporter */
static uint64_t perft_divide(board_t* brd, state_info_t* st, int depth, color_t active_color) {
    printf("  >>> Divide-and-Conquer Breakdown (Depth %d) <<<\n", depth);
    octopssp_prep_node_state(brd, st, active_color);
    uint64_t total_nodes = 0ULL;
    move_picker_t picker;
    uint16_t move;

    if (active_color == COLOR_WHITE) {
        /* Stage 2 */
        octopssp_prep_stage2_movegens_white(&picker, brd, st, MOVE_NONE);
        while ((move = octopssp_get_next_move_white(&picker, brd, st)) != MOVE_NONE) {
            if (octopssp_leaves_king_in_check_white(brd, move, st)) continue;

            square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
            square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
            uint8_t  flags    = UNPACK_MOVE_FLAGS(move);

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
                octopssp_make_move_white(brd, move, &child_st, st);
                child_nodes = perft_driver(brd, &child_st, depth - 1, COLOR_BLACK);
                octopssp_unmake_move_white(brd, move, &child_st);
            }

            total_nodes += child_nodes;
            if (promo_char) {
                printf("    %s%s%c : %llu\n", from_str, to_str, promo_char, (unsigned long long)child_nodes);
            } else {
                printf("    %s%s   : %llu\n", from_str, to_str, (unsigned long long)child_nodes);
            }
        }

        /* Stage 3 */
        octopssp_prep_stage3_movegens_white(&picker, brd, st, MOVE_NONE);
        while ((move = octopssp_get_next_move_white(&picker, brd, st)) != MOVE_NONE) {
            if (octopssp_leaves_king_in_check_white(brd, move, st)) continue;

            square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
            square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
            uint8_t  flags    = UNPACK_MOVE_FLAGS(move);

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
                octopssp_make_move_white(brd, move, &child_st, st);
                child_nodes = perft_driver(brd, &child_st, depth - 1, COLOR_BLACK);
                octopssp_unmake_move_white(brd, move, &child_st);
            }

            total_nodes += child_nodes;
            if (promo_char) {
                printf("    %s%s%c : %llu\n", from_str, to_str, promo_char, (unsigned long long)child_nodes);
            } else {
                printf("    %s%s   : %llu\n", from_str, to_str, (unsigned long long)child_nodes);
            }
        }
    } else {
        /* Stage 2 */
        octopssp_prep_stage2_movegens_black(&picker, brd, st, MOVE_NONE);
        while ((move = octopssp_get_next_move_black(&picker, brd, st)) != MOVE_NONE) {
            if (octopssp_leaves_king_in_check_black(brd, move, st)) continue;

            square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
            square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
            uint8_t  flags    = UNPACK_MOVE_FLAGS(move);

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
                octopssp_make_move_black(brd, move, &child_st, st);
                child_nodes = perft_driver(brd, &child_st, depth - 1, COLOR_WHITE);
                octopssp_unmake_move_black(brd, move, &child_st);
            }

            total_nodes += child_nodes;
            if (promo_char) {
                printf("    %s%s%c : %llu\n", from_str, to_str, promo_char, (unsigned long long)child_nodes);
            } else {
                printf("    %s%s   : %llu\n", from_str, to_str, (unsigned long long)child_nodes);
            }
        }

        /* Stage 3 */
        octopssp_prep_stage3_movegens_black(&picker, brd, st, MOVE_NONE);
        while ((move = octopssp_get_next_move_black(&picker, brd, st)) != MOVE_NONE) {
            if (octopssp_leaves_king_in_check_black(brd, move, st)) continue;

            square_t from_sq = (square_t)UNPACK_MOVE_FROM(move);
            square_t to_sq   = (square_t)UNPACK_MOVE_TO(move);
            uint8_t  flags    = UNPACK_MOVE_FLAGS(move);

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
                octopssp_make_move_black(brd, move, &child_st, st);
                child_nodes = perft_driver(brd, &child_st, depth - 1, COLOR_WHITE);
                octopssp_unmake_move_black(brd, move, &child_st);
            }

            total_nodes += child_nodes;
            if (promo_char) {
                printf("    %s%s%c : %llu\n", from_str, to_str, promo_char, (unsigned long long)child_nodes);
            } else {
                printf("    %s%s   : %llu\n", from_str, to_str, (unsigned long long)child_nodes);
            }
        }
    }

    return total_nodes;
}
#endif

/* NOTE: The expected leaf-count values in the ASSERT_PERFT statements below are verified, canonical ground-truth values and MUST NOT be changed during maintenance or refactoring. */
static void run_perft_suite(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Layer 4C: Multi-Depth Perft Suite\n");
    printf("=====================================================\n");

#if defined(DEBUG)
    clock_t start_time = clock();
#endif

    board_t brd;
    state_info_t st;
    color_t active_color;

    /* Test Position 1: Startpos (Depth 1..5) */
    printf("\n--- Position 1: Startpos ---\n");
    setup_fen(&brd, &st, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", &active_color);
    ASSERT_PERFT(20ULL,       perft_driver(&brd, &st, 1, active_color), "Startpos Depth 1");
    ASSERT_PERFT(400ULL,      perft_driver(&brd, &st, 2, active_color), "Startpos Depth 2");
    ASSERT_PERFT(8902ULL,     perft_driver(&brd, &st, 3, active_color), "Startpos Depth 3");
    ASSERT_PERFT(197281ULL,   perft_driver(&brd, &st, 4, active_color), "Startpos Depth 4");
    ASSERT_PERFT(4865609ULL,  perft_driver(&brd, &st, 5, active_color), "Startpos Depth 5");

    /* Test Position 2: Kiwipete (Depth 1..4 / 5 in DEBUG) */
    printf("\n--- Position 2: Kiwipete ---\n");
    setup_fen(&brd, &st, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", &active_color);
    ASSERT_PERFT(48ULL,       perft_driver(&brd, &st, 1, active_color), "Kiwipete Depth 1");
    ASSERT_PERFT(2039ULL,     perft_driver(&brd, &st, 2, active_color), "Kiwipete Depth 2");
    ASSERT_PERFT(97862ULL,    perft_driver(&brd, &st, 3, active_color), "Kiwipete Depth 3");
#if defined(VERIFY_STATE)
    printf("\n--- Running Divide-and-Conquer perft_divide for Kiwipete Depth 4 ---\n");
    uint64_t div_nodes = perft_divide(&brd, &st, 4, active_color);
    ASSERT_PERFT(4085603ULL,  div_nodes, "Kiwipete Depth 4 (Divide)");
#else
    ASSERT_PERFT(4085603ULL,  perft_driver(&brd, &st, 4, active_color), "Kiwipete Depth 4");
#endif
#if defined(DEBUG)
    ASSERT_PERFT(193690690ULL, perft_driver(&brd, &st, 5, active_color), "Kiwipete Depth 5");
#endif

    /* Test Position 3: Silverman En Passant & Pin Focus (Depth 1..5) */
    printf("\n--- Position 3: En Passant & Pin Focus ---\n");
    setup_fen(&brd, &st, "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", &active_color);
    ASSERT_PERFT(14ULL,       perft_driver(&brd, &st, 1, active_color), "Position 3 Depth 1");
    ASSERT_PERFT(191ULL,      perft_driver(&brd, &st, 2, active_color), "Position 3 Depth 2");
    ASSERT_PERFT(2812ULL,     perft_driver(&brd, &st, 3, active_color), "Position 3 Depth 3");
    ASSERT_PERFT(43238ULL,    perft_driver(&brd, &st, 4, active_color), "Position 3 Depth 4");
    ASSERT_PERFT(674624ULL,   perft_driver(&brd, &st, 5, active_color), "Position 3 Depth 5");

    /* Test Position 4: Castling & Check Focus (Depth 1..4 / 5 in DEBUG) */
    printf("\n--- Position 4: Castling & Check Focus ---\n");
    setup_fen(&brd, &st, "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", &active_color);
    ASSERT_PERFT(6ULL,        perft_driver(&brd, &st, 1, active_color), "Position 4 Depth 1");
    ASSERT_PERFT(264ULL,      perft_driver(&brd, &st, 2, active_color), "Position 4 Depth 2");
    ASSERT_PERFT(9467ULL,     perft_driver(&brd, &st, 3, active_color), "Position 4 Depth 3");
    ASSERT_PERFT(422333ULL,   perft_driver(&brd, &st, 4, active_color), "Position 4 Depth 4");
#if defined(DEBUG)
    ASSERT_PERFT(15833292ULL, perft_driver(&brd, &st, 5, active_color), "Position 4 Depth 5");
#endif

    /* Test Position 5: Talkchess Complex Promotions (Depth 1..4 / 5 in DEBUG) */
    printf("\n--- Position 5: Talkchess Complex Promotions ---\n");
    setup_fen(&brd, &st, "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", &active_color);
    ASSERT_PERFT(44ULL,       perft_driver(&brd, &st, 1, active_color), "Position 5 Depth 1");
    ASSERT_PERFT(1486ULL,     perft_driver(&brd, &st, 2, active_color), "Position 5 Depth 2");
    ASSERT_PERFT(62379ULL,    perft_driver(&brd, &st, 3, active_color), "Position 5 Depth 3");
    ASSERT_PERFT(2103487ULL,  perft_driver(&brd, &st, 4, active_color), "Position 5 Depth 4");
#if defined(DEBUG)
    ASSERT_PERFT(89941194ULL, perft_driver(&brd, &st, 5, active_color), "Position 5 Depth 5");
#endif

    /* Test Position 6: Symmetrical Stress Test (Depth 1..4 / 5 in DEBUG) */
    printf("\n--- Position 6: Symmetrical Stress Test ---\n");
    setup_fen(&brd, &st, "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", &active_color);
    ASSERT_PERFT(46ULL,       perft_driver(&brd, &st, 1, active_color), "Position 6 Depth 1");
    ASSERT_PERFT(2079ULL,     perft_driver(&brd, &st, 2, active_color), "Position 6 Depth 2");
    ASSERT_PERFT(89890ULL,    perft_driver(&brd, &st, 3, active_color), "Position 6 Depth 3");
    ASSERT_PERFT(3894594ULL,  perft_driver(&brd, &st, 4, active_color), "Position 6 Depth 4");
#if defined(DEBUG)
    ASSERT_PERFT(164075551ULL, perft_driver(&brd, &st, 5, active_color), "Position 6 Depth 5");
#endif

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n",
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
#if defined(DEBUG)
    clock_t end_time = clock();
    double elapsed_sec = (double)(end_time - start_time) / CLOCKS_PER_SEC;
    double nps = (elapsed_sec > 0.0) ? ((double)total_nodes_all_tests / elapsed_sec) : 0.0;
    printf("  Total perft nodes evaluated: %llu\n", (unsigned long long)total_nodes_all_tests);
    printf("  Total execution time       : %.4f s\n", elapsed_sec);
    printf("  Average NPS                : %.2f MNPS (%.0f NPS)\n", nps / 1e6, nps);
#endif
    printf("=====================================================\n");
}

int main(void) {
    octopssp_init_bitboards();
    run_perft_suite();
    return (tests_passed == tests_run) ? EXIT_SUCCESS : EXIT_FAILURE;
}
