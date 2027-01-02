# uci-protocol-and-octopus-commands.md — Layer 7 Protocol & Command Reference

## Executive Summary & Interface Taxonomy
This document serves as the authoritative single source of truth (SSOT) for all Universal Chess Interface (UCI) protocol commands, engine configuration options, extended console commands, and command-line execution modes currently implemented and available in the **Octopus** chess engine binary (`octopus`).

As Layer 7 develops across its sub-phases (7-a board state & basic UCI loop, 7-b1 single-threaded search & time controls, 7-b2 Lazy SMP & pondering, 7-c database probing, and 7-d operational modes), this document is kept continuously synchronized with the active codebase. All commands and options listed herein have verified, working C11 implementations in the current Layer 7 compilation baseline.

The interface is organized into four distinct compliance tiers:

1. **[Native UCI]**: Standard protocol commands and options conforming strictly to the official UCI specification.
2. **[Octopus Extension — Engine Option]**: Custom engine options registered during the `uci` handshake using standard `option name <id> type ...` syntax. Recognized and parsed by standard UCI GUIs without error.
3. **[Octopus Extension — Custom Command]**: Custom interactive console commands usable directly from an interactive engine console or script.
4. **[Octopus Extension — CLI Execution Flag]**: Standalone operational modes passed as command-line arguments when invoking the `octopus` binary (`./octopus [flag]`).

---

## 1. Primary Engine Initialization & Handshake Commands

| Command Signature | Compliance Tier | Target Subsystem | Description & Protocol Output |
| :--- | :--- | :--- | :--- |
| `uci` | **[Native UCI]** | Layer 7-a Gateway | Initiates standard UCI handshake and unlocks post-handshake protocol command handling. Pre-handshake input lines are ignored to prevent connection garble errors.<br>**Response Output:**<br>`id name Octopus <build_tag>`<br>`id author Octopus Development Team`<br>`option name ...`<br>`uciok` |
| `isready` | **[Native UCI]** | Layer 7-a Gateway | Executes a structural board integrity audit (`octopus_board_check(brd)`) and state verification. Responds with `readyok`. Trailing unexpected parameters emit `info string Unknown parameter '<param>'`. |
| `setoption name <id> [value <x>]` | **[Native UCI]** | Layer 7-a Options | Sets runtime engine options (`Hash`, `Threads`, `Ponder`, `SyzygyPath`, `OwnBook`, `BookDepth`, `UCI_Chess960`, `Move Overhead`, `NNUEFile`). Invalid option names or out-of-bounds parameters emit `info string Unknown parameter '<param>'`. |
| `ucinewgame` | **[Native UCI]** | Layer 7-a State | Signals a new game starting. Stops any active search and resets board state to standard starting position FEN (`OCTOPUS_STARTPOS_FEN`). Trailing unexpected parameters emit `info string Unknown parameter '<param>'`. |
| `stop` | **[Native UCI]** | Layer 7-b Gateway | Aborts any running search immediately and emits `bestmove <move>`. If no search is running, emits `info string Process stopped` and `bestmove 0000`. Trailing unexpected parameters emit `info string Unknown parameter '<param>'`. |
| `ponderhit` | **[Native UCI]** | Layer 7-b2 Gateway | Signals that the opponent played the pondered move during `go ponder`. Transitions `g_time_control` from infinite pondering to live clock management (`wtime`/`btime`/`winc`/`binc`) and starts the watchdog timer without restarting the search. |
| `quit` / `exit` | **[Native UCI]** | Layer 7-a/7-b2 Gateway | Aborts any active search (suppressing `bestmove`), shuts down the persistent Lazy SMP worker pool, terminates the stdin reader loop, and exits with status code 0. |

---

## 2. Board Position Setup Commands

| Command Signature | Compliance Tier | Target Subsystem | Description & Operational Behavior |
| :--- | :--- | :--- | :--- |
| `position startpos` | **[Native UCI]** | Layer 7-a State | Resets `board_t` to standard starting position FEN (`rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1`). |
| `position startpos moves <m1> <m2> ...` | **[Native UCI]** | Layer 7-a & Layer 4 | Resets board to STARTPOS and sequentially applies listed moves using pure Layer 4 state transitions (`octopssp_make_move`). |
| `position fen <fenstring>` | **[Native UCI]** | Layer 7-a State | Parses arbitrary FEN into internal `board_t` bitboards, piece occupancies, rotated line-slices, and `state_info_t` history frames via `octopus_set_board_fen()`. |
| `position fen <fenstring> moves <m1> ...` | **[Native UCI]** | Layer 7-a & Layer 4 | Parses FEN position into `board_t` and sequentially applies listed move strings. Unrecognized subcommands produce `info string Unknown parameter '<param>'`. |

---

## 3. Standard Native UCI Engine Options (`setoption`)

Standard options registered during the `uci` handshake (`src/uci/uci_options.c`) that standard chess GUIs natively expect and control.

| Option Name (`id`) | Type | Default | Valid Range / Options | Target Subsystem | Functional Description |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `Hash` | `spin` | `32` | `1` to `131072` (MB) | Layer 3 Transposition | Upper-bound total memory budget across all 4 transposition tables: each mainline TT (`tt_white`/`tt_black`) receives `floor_pow2(Hash / 3)` MB and each QTT (`qtt_white`/`qtt_black`) receives `floor_pow2(Hash / 6)` MB. Ignored while search is active. |
| `Threads` | `spin` | `16` | `1` to `128` | Layer 7-b2 Lazy SMP | Sets persistent Lazy SMP worker thread count (`search_smp.c`). Helper threads (`Threads - 1`) run staggered depth and `gamma` offsets over shared lockless TT/QTT. Ignored while search is active. |
| `SyzygyPath` | `string` | `<empty>` | Valid Directory Path | Phase 7-c Tablebases | Configures disk directory path for Syzygy WDL/DTZ endgame tablebases (option hook registered; probing deferred to Phase 7-c). |
| `Ponder` | `check` | `true` | `true`, `false` | Layer 7-b2 Gateway | Advertises UCI pondering support (`go ponder` / `ponderhit`). |
| `UCI_Chess960` | `check` | `false` | `true`, `false` | Layer 7-a Options | Toggles Chess960 (Fischer Random Chess) rules (registered option hook; default `false`). |
| `Move Overhead` | `spin` | `10` | `0` to `5000` (ms) | Layer 7-b1 Time Control | Communication and GUI lag buffer subtracted from remaining clock time per move (also accepts `MoveOverhead`). |

---

## 4. Custom Octopus Engine Options (`setoption`)

Custom options registered during the `uci` handshake using standard protocol syntax (`option name <id> type ...`).

| Option Name (`id`) | Type | Default | Valid Range / Options | Target Subsystem | Functional Description |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `OwnBook` | `check` | `true` | `true`, `false` | **[Extension]** Phase 7-c Book | Toggles "Stage 0" opening book probing using `octo_book.bin` (option hook registered; probing deferred to Phase 7-c). |
| `BookDepth` | `spin` | `30` | `1` to `100` (plies) | **[Extension]** Phase 7-c Book | Maximum game ply threshold for querying opening book (option hook registered; probing deferred to Phase 7-c). |
| `NNUEFile` | `string` | `<empty>` | Valid `.nnue` File Path | **[Extension]** Layer 5/7 NNUE | Dynamically loads and verifies a custom HalfKAv2_hm `.nnue` weights file at runtime (ignored while search is active). |

---

## 5. Search & Diagnostic Execution Commands (`go`)

Commands for launching asynchronous MTD(f) Lazy SMP search or executing diagnostic benchmarks directly from the UCI prompt or engine console.

| Command Signature | Compliance Tier | Target Subsystem | Description & Operational Behavior |
| :--- | :--- | :--- | :--- |
| `go [params...]` | **[Native UCI]** | Layer 7-b1/7-b2 Search | Launches asynchronous Lazy SMP MTD(f) iterative deepening search. Supports `wtime <ms>`, `btime <ms>`, `winc <ms>`, `binc <ms>`, `movestogo <n>`, `movetime <ms>`, `depth <n>`, `nodes <n>`, `infinite`, and `ponder`.<br>**Time Control:** Uses `game_ply` opening dampener (`40% -> 100%` over plies `0..20` when `movestogo` is omitted) and predictive next-depth soft-limit cutoff.<br>**Protocol Output:** Emits `info depth ... seldepth ... score cp ... [lowerbound|upperbound] nodes ... nps ... hashfull ... time ... pv ...` (aggregating total nodes and max `seldepth` across all Lazy SMP threads, plus per-search `hashfull` per-mille occupancy sampled across `tt_white`/`tt_black` and `qtt_white`/`qtt_black`) followed by `bestmove <move>`. |
| `go perft <depth>` | **[Extension]** | Layer 4 MoveGen | Executes a leaf-node move generation benchmark from current board position up to depth $d$. |
| `go eval` | **[Extension]** | Layer 5 NNUE | Executes Layer 5 HalfKAv2_hm NNUE forward inference on current board position. |

---

## 6. Interactive Debug Console Commands

Commands recognized by the Layer 7 input reader thread during interactive engine console sessions.

| Command Signature | Compliance Tier | Target Subsystem | Description & Output |
| :--- | :--- | :--- | :--- |
| `d` / `display` | **[Extension]** | Layer 7-a Display | Pretty-prints 8x8 ASCII board layout, active side, FEN string, 792-key Zobrist hash, halfmove clock, game ply, and `octopus_board_check()` structural integrity status. Trailing unexpected parameters emit `info string Unknown parameter '<param>'`. |

---

## 7. Standalone Command-Line Execution Flags (CLI Invocations)

Operational modes executed as binary CLI flags when invoking the engine executable (`./octopus [flag]`) in `src/octopus.c`:

| CLI Flag | Compliance Tier | Target Subsystem | Functional Description |
| :--- | :--- | :--- | :--- |
| `./octopus` (bare) | **[Native UCI]** | Layer 7 Gateway | Default execution mode. Launches interactive UCI loop on `stdin` directly when invoked with zero CLI flags. |
| `--uci` | **[Native UCI]** | Layer 7 Gateway | Explicit UCI gateway invocation flag (equivalent to zero-argument default execution). |
| `--help` / `-h` | **[Extension]** | CLI Infrastructure | Displays binary CLI usage help and available execution flags. |
| `--version` / `-v` | **[Extension]** | CLI Infrastructure | Displays engine version and author information. |
| `--eval-diag` | **[Extension]** | Layer 5 NNUE | Executes HalfKAv2_hm network accumulator parity and SIMD forward inference diagnostics. |
| `--nnue-file <path>` / `--eval-weights <path>` / `--weight-set <path>` | **[Extension]** | Layer 5 NNUE | Specifies custom network weights file path for startup loading and evaluation. |
| `--load-dataset <path>` | **[Extension]** | Layer 5 NNUE | Loads FEN evaluation dataset file for offline validation. |
| `--load-binpack <path>` | **[Extension]** | Layer 5 NNUE | Loads binary binpack dataset file for offline validation. |
| `--verify-state` | **[Extension]** | Layer 7-a State | Executes standalone board bitboard and state info structural integrity verification. |
| `--perft <depth>` | **[Extension]** | Layer 4 MoveGen | Executes root state verification and leaf-node perft benchmark. |

---

## 8. Maintainability & Repository Synchronization Guardrail

In accordance with `AGENTS.md` and `L7_OPS-UCI.md`:
* **Single Source of Truth**: All implemented UCI commands, options, and extended flags MUST be cataloged in this reference document.
* **Synchronization Invariant**: As Phase 7-c database probing (`OwnBook` / `octo_book.bin`, `SyzygyPath`) and Phase 7-d operational modes (`--selfplay`, `--spsa`) move from technical specifications into active implementation, this document MUST be updated in the exact same turn to add those features.
