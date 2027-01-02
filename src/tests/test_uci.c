/* =========================================================================
 * src/tests/test_uci.c - Layer 7-a: Universal Chess Interface Test Suite
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11) + POSIX.1-2008
 * ========================================================================= */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include <fcntl.h>

#include "types.h"
#include "chess.h"
#include "bitboards.h"
#include "state_info.h"
#include "literals.h"
#include "uci.h"
#include "uci_parser.h"
#include "uci_handlers.h"
#include "uci_position.h"
#include "uci_options.h"
#include "uci_display.h"
#include "tt.h"
#include "qtt.h"

static int tests_run = 0;
static int tests_passed = 0;

#define ASSERT_TEST(cond, name) \
    do { \
        tests_run++; \
        if (cond) { \
            tests_passed++; \
            printf("[PASS] %s\n", name); \
        } else { \
            printf("[FAIL] %s (line %d)\n", name, __LINE__); \
        } \
    } while (0)

static int g_saved_stdout_fd = -1;

static void suppress_stdout(void) {
#ifndef VERIFY_STATE
    fflush(stdout);
    g_saved_stdout_fd = dup(STDOUT_FILENO);
    int null_fd = open("/dev/null", O_WRONLY);
    if (null_fd >= 0) {
        dup2(null_fd, STDOUT_FILENO);
        close(null_fd);
    }
#endif
}

static void restore_stdout(void) {
#ifndef VERIFY_STATE
    if (g_saved_stdout_fd >= 0) {
        fflush(stdout);
        dup2(g_saved_stdout_fd, STDOUT_FILENO);
        close(g_saved_stdout_fd);
        g_saved_stdout_fd = -1;
    }
#endif
}

/* ------------------------------------------------------------------------- */
/* Test Suite 1: Gateway Initialization & Default Options                   */
/* ------------------------------------------------------------------------- */
static void test_uci_init_and_defaults(void) {
    printf("\n--- Test Suite 1: Gateway Initialization & Default Options ---\n");

    octopssp_init_bitboards();
    octopus_zobrist_init();

    suppress_stdout();
    octopus_uci_init();
    restore_stdout();

    uci_state_t* state = octopus_uci_get_state();
    ASSERT_TEST(state != NULL, "Global uci_state_t pointer is non-NULL");
    ASSERT_TEST(state->quit_flag == false, "Initial quit_flag is false");
    ASSERT_TEST(state->uci_handshake_done == false, "Initial uci_handshake_done flag is false");
    ASSERT_TEST(state->is_searching == false, "Initial is_searching flag is false");
    ASSERT_TEST(octopus_board_check(&state->current_board), "Initial startpos board passes structural invariant check");
    ASSERT_TEST(state->current_state.zobrist != 0ULL, "Initial board Zobrist hash signature is non-zero");

    uci_options_t* options = octopus_uci_get_options();
    ASSERT_TEST(options != NULL, "Global uci_options_t pointer is non-NULL");
    ASSERT_TEST(options->hash_size_mb == 32, "Default Hash size option is 32 MB");
    ASSERT_TEST(options->num_threads == 16, "Default Threads count option is 16");
    ASSERT_TEST(options->own_book == true, "Default OwnBook option is true");
    ASSERT_TEST(options->book_depth == 30, "Default BookDepth option is 30");
    ASSERT_TEST(options->ponder == true, "Default Ponder option is true");
    ASSERT_TEST(options->syzygy_path[0] == '\0', "Default SyzygyPath is empty string");
    ASSERT_TEST(tt_white != NULL && tt_black != NULL, "Mainline TTs (tt_white, tt_black) non-NULL on uci_init");
    ASSERT_TEST(qtt_white != NULL && qtt_black != NULL, "Quiescence TTs (qtt_white, qtt_black) non-NULL on uci_init");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 2: FEN Parsing, Export, and Structural Invariant Audit        */
/* ------------------------------------------------------------------------- */
static void test_uci_fen_parsing(void) {
    printf("\n--- Test Suite 2: FEN Parsing, Export & Invariant Verification ---\n");

    board_t brd;
    state_info_t st;
    char fen_out[256];

    /* 1. Standard Startpos FEN */
    suppress_stdout();
    bool ok = octopus_set_board_fen(OCTOPUS_STARTPOS_FEN, &brd, &st);
    restore_stdout();

    ASSERT_TEST(ok, "octopus_set_board_fen parses standard startpos FEN successfully");
    ASSERT_TEST(st.castling_rights == 0x0F, "Startpos FEN sets full castling rights (0x0F)");
    ASSERT_TEST(st.en_passant_sq == SQ_NONE, "Startpos FEN sets en_passant_sq to SQ_NONE");

    suppress_stdout();
    octopus_get_board_fen(&brd, &st, fen_out, sizeof(fen_out));
    restore_stdout();

    ASSERT_TEST(strcmp(fen_out, OCTOPUS_STARTPOS_FEN) == 0, "octopus_get_board_fen reproduces exact startpos FEN string");

    uint64_t zob_calc = octopus_zobrist_calculate(&brd, &st);
    ASSERT_TEST(zob_calc == brd.zobrist, "Recalculated Zobrist key matches board Zobrist hash");

    /* 2. KiwiPete Complex Position FEN */
    const char* kiwipete_fen = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1pw1PN2/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
    suppress_stdout();
    ok = octopus_set_board_fen(kiwipete_fen, &brd, &st);
    restore_stdout();

    ASSERT_TEST(ok, "octopus_set_board_fen parses KiwiPete complex benchmark position FEN");
    ASSERT_TEST(st.castling_rights == (CASTLE_WK_MASK | CASTLE_WQ_MASK | CASTLE_BK_MASK | CASTLE_BQ_MASK),
                "KiwiPete FEN sets all 4 castling rights bits");
    ASSERT_TEST(octopus_board_check(&brd), "KiwiPete position passes dual-perspective board check");

    /* 3. En-Passant Active Square FEN */
    const char* ep_fen = "rnbqkbnr/ppppp1pp/8/8/4Pp2/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1";
    suppress_stdout();
    ok = octopus_set_board_fen(ep_fen, &brd, &st);
    restore_stdout();

    ASSERT_TEST(ok, "octopus_set_board_fen parses active en-passant square FEN");
    ASSERT_TEST(st.en_passant_sq == SQ_E3, "En-passant target square correctly mapped to SQ_E3");

    /* 4. Invalid FEN Error Handling */
    suppress_stdout();
    bool err1 = octopus_set_board_fen(NULL, &brd, &st);
    bool err2 = octopus_set_board_fen("", &brd, &st);
    bool err3 = octopus_set_board_fen("invalid_fen_format", &brd, &st);
    restore_stdout();

    ASSERT_TEST(err1 == false, "octopus_set_board_fen rejects NULL input string");
    ASSERT_TEST(err2 == false, "octopus_set_board_fen rejects empty input string");
    ASSERT_TEST(err3 == false, "octopus_set_board_fen rejects malformed input string");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 3: Engine Option Table Management                             */
/* ------------------------------------------------------------------------- */
static void test_uci_setoption(void) {
    printf("\n--- Test Suite 3: Engine Option Table Management ---\n");

    suppress_stdout();
    octopus_uci_init();
    restore_stdout();

    uci_options_t* opts = octopus_uci_get_options();

    /* Valid Option Updates */
    suppress_stdout();
    octopus_uci_cmd_setoption("name Hash value 512");
    restore_stdout();
    ASSERT_TEST(opts->hash_size_mb == 512, "setoption successfully updates Hash size to 512 MB");
    ASSERT_TEST(tt_num_buckets > 0, "Main TT buckets allocated after Hash setoption");
    ASSERT_TEST(qtt_num_buckets > 0, "QTT buckets allocated after Hash setoption");
    {
        size_t total_hash_bytes = (2ULL * tt_num_buckets * sizeof(tt_bucket_t)) +
                                  (2ULL * qtt_num_buckets * sizeof(qtt_bucket_t));
        ASSERT_TEST(total_hash_bytes == 384ULL * 1024ULL * 1024ULL,
                    "Hash=512 allocates 2x128MB TT + 2x64MB QTT = 384MB total (<= 512MB)");
        size_t m_mb = 0, q_mb = 0;
        octopus_uci_calc_hash_budgets(98304U, &m_mb, &q_mb);
        ASSERT_TEST(m_mb == 32768U && q_mb == 16384U, "Hash=98304 (96GB) -> 32GB/TT + 16GB/QTT = 96GB");
        octopus_uci_calc_hash_budgets(65536U, &m_mb, &q_mb);
        ASSERT_TEST(m_mb == 16384U && q_mb == 8192U, "Hash=65536 (64GB) -> 16GB/TT + 8GB/QTT = 48GB");
        octopus_uci_calc_hash_budgets(32U, &m_mb, &q_mb);
        ASSERT_TEST(m_mb == 8U && q_mb == 4U, "Hash=32 -> 8MB/TT + 4MB/QTT = 24MB");
        octopus_uci_calc_hash_budgets(1U, &m_mb, &q_mb);
        ASSERT_TEST(m_mb == 0U && q_mb == 0U, "Hash=1 -> 0MB/TT + 0MB/QTT (minimal 1-bucket fallback)");
    }

    suppress_stdout();
    octopus_uci_cmd_setoption("name Threads value 32");
    restore_stdout();
    ASSERT_TEST(opts->num_threads == 32, "setoption successfully updates Threads count to 32");

    suppress_stdout();
    octopus_uci_cmd_setoption("name OwnBook value false");
    restore_stdout();
    ASSERT_TEST(opts->own_book == false, "setoption successfully updates OwnBook boolean to false");

    suppress_stdout();
    octopus_uci_cmd_setoption("name BookDepth value 40");
    restore_stdout();
    ASSERT_TEST(opts->book_depth == 40, "setoption successfully updates BookDepth integer to 40");

    suppress_stdout();
    octopus_uci_cmd_setoption("name Ponder value false");
    restore_stdout();
    ASSERT_TEST(opts->ponder == false, "setoption successfully updates Ponder boolean to false");

    suppress_stdout();
    octopus_uci_cmd_setoption("name SyzygyPath value /opt/chess/syzygy");
    restore_stdout();
    ASSERT_TEST(strcmp(opts->syzygy_path, "/opt/chess/syzygy") == 0, "setoption successfully updates SyzygyPath string");

    /* Out-of-Bounds Protection & Diagnostic Parameter Error Output */
    suppress_stdout();
    octopus_uci_cmd_setoption("name Hash value 0");
    octopus_uci_cmd_setoption("name Threads value 256");
    octopus_uci_cmd_setoption("name InvalidOption value 100");
    restore_stdout();
    ASSERT_TEST(opts->hash_size_mb == 512, "setoption rejects out-of-bounds Hash value < 1");
    ASSERT_TEST(opts->num_threads == 32, "setoption rejects out-of-bounds Threads count > 128");
}

/* ------------------------------------------------------------------------- */
/* Test Suite 4: UCI Line Execution Dispatcher & Decoupled Error Verification*/
/* ------------------------------------------------------------------------- */
static void test_uci_command_dispatch(void) {
    printf("\n--- Test Suite 4: UCI Line Execution Dispatcher & Protocol Edge Cases ---\n");

    suppress_stdout();
    octopus_uci_init();
    restore_stdout();

    uci_state_t* state = octopus_uci_get_state();

    /* 1. Pre-Handshake Input Filtering */
    suppress_stdout();
    octopus_uci_execute_line("garbled input before uci");
    octopus_uci_execute_line("isready");
    restore_stdout();
    ASSERT_TEST(state->uci_handshake_done == false, "Pre-UCI commands do not trigger handshake flag");

    /* 2. Primary UCI Handshake Command */
    suppress_stdout();
    octopus_uci_execute_line("uci");
    restore_stdout();
    ASSERT_TEST(state->uci_handshake_done == true, "Executing 'uci' command sets uci_handshake_done flag to true");
    ASSERT_TEST(state->quit_flag == false, "Executing 'uci' command preserves active state");

    suppress_stdout();
    octopus_uci_execute_line("isready");
    restore_stdout();
    ASSERT_TEST(state->quit_flag == false, "Executing 'isready' command preserves active state");

    /* 3. Position Command Dispatching */
    suppress_stdout();
    octopus_uci_execute_line("position startpos");
    restore_stdout();
    ASSERT_TEST(octopus_board_check(&state->current_board), "Executing 'position startpos' retains valid board state");

    suppress_stdout();
    octopus_uci_execute_line("position startpos moves e2e4 e7e5 g1f3 b8c6");
    restore_stdout();
    ASSERT_TEST(state->current_state.game_ply == 4, "Executing 'position startpos moves ...' updates game ply count to 4");
    ASSERT_TEST(octopus_board_check(&state->current_board), "Board state remains strictly valid after moves processing");

    suppress_stdout();
    octopus_uci_execute_line("position fen r3k2r/p1ppqpb1/bn2pnp1/3PN3/1pw1PN2/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1 moves e5d7");
    restore_stdout();
    ASSERT_TEST(octopus_board_check(&state->current_board), "Position setup with FEN and move list retains board validity");

    /* 4. Direct X-Macro Table Parser Invariant Audit */
    suppress_stdout();
    octopus_uci_parse_line("go");
    octopus_uci_parse_line("go perft 3");
    octopus_uci_parse_line("go eval");
    octopus_uci_parse_line("go to-infinity-and-beyond");
    octopus_uci_parse_line("what do you mean?");
    octopus_uci_parse_line("stop now");
    restore_stdout();

    /* Verify string table accessors remain valid for active localization catalog */
    const char* unknown_cmd_pattern = literals_get_str(STR_UCI_UNKNOWN_COMMAND);
    const char* unknown_param_pattern = literals_get_str(STR_UCI_UNKNOWN_PARAMETER);

    ASSERT_TEST(unknown_cmd_pattern != NULL && strlen(unknown_cmd_pattern) > 0,
                "literals_get_str(STR_UCI_UNKNOWN_COMMAND) returns valid catalog pattern");
    ASSERT_TEST(unknown_param_pattern != NULL && strlen(unknown_param_pattern) > 0,
                "literals_get_str(STR_UCI_UNKNOWN_PARAMETER) returns valid catalog pattern");
    ASSERT_TEST(state->quit_flag == false,
                "Executing commands with unexpected tokens preserves active engine state");

    /* 5. Skeleton Stop Command Handling */
    suppress_stdout();
    /* Idle stop test */
    state->is_searching = false;
    octopus_uci_execute_line("stop");
    ASSERT_TEST(state->is_searching == false, "Idle 'stop' command is safely ignored");

    /* Active stop test */
    state->is_searching = true;
    octopus_uci_execute_line("stop");
    ASSERT_TEST(state->is_searching == false, "Active 'stop' command aborts running search process");
    restore_stdout();

    /* 6. Display & Reset */
    suppress_stdout();
    octopus_uci_execute_line("d");
    octopus_uci_execute_line("ucinewgame");
    restore_stdout();
    ASSERT_TEST(state->current_state.game_ply == 0, "Executing 'ucinewgame' resets game ply to 0");

    /* 7. Terminal Quit Command */
    suppress_stdout();
    octopus_uci_execute_line("quit");
    restore_stdout();
    ASSERT_TEST(state->quit_flag == true, "Executing 'quit' command sets quit_flag to true");
}

/* ------------------------------------------------------------------------- */
/* Test Suite Runner Main Entry Point                                        */
/* ------------------------------------------------------------------------- */
int main(void) {
    printf("=====================================================\n");
    printf("  OctoPSSP Layer 7 (UCI) Unit & Command Test Suite   \n");
    printf("=====================================================\n");

    test_uci_init_and_defaults();
    test_uci_fen_parsing();
    test_uci_setoption();
    test_uci_command_dispatch();

    printf("\n=====================================================\n");
    printf("  Results: %d / %d tests passed (%s)\n",
           tests_passed, tests_run, (tests_passed == tests_run) ? "SUCCESS" : "FAILURE");
    printf("=====================================================\n");

    return (tests_passed == tests_run) ? EXIT_SUCCESS : EXIT_FAILURE;
}
