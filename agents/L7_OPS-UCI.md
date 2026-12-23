# L7_OPS-UCI.md — Layer 7 Architectural Specifications & Operational Guardrails

## Executive Overview
This document defines the authoritative architectural specifications, memory models, protocol contracts, and operational guardrails for **Layer 7 (Engine Control, UCI Gateway & Probing Subsystem)** of the **Octopus Ecosystem**. Layer 7 forms the uppermost layer of the core `octopus` executable runtime, interfacing external UCI callers, board position management, database probing, and integrated engine operational modes directly with the underlying **OctoPSSP** search kernel (Layers 1–6).

---

## 1. Naming, C11 Coding Standards & System Taxonomy

### Architecture Boundaries
* **The Octopus Binary (`octopus`)**: Strictly encompasses **Layers 1 through 7**. Written in pure C11 (`-std=c11`), it maintains a zero-external-dependency baseline (free from PyTorch, ROCm, or heavy ML frameworks).
* **"Layer 8" Distinction**: Refers informally to post-compilation offline developer tooling (PyTorch QAT GPU training, standalone `buildbook` binary serializer). Layer 8 is explicitly **NOT** part of the internal 7-layer architecture of the `octopus` engine binary.

### Code Conventions
* **Identifier Syntax**: All types, variables, functions, constants, macros, and enum fields MUST strictly use `snake_case` (e.g., `octopus_fen_parse`, `octopus_zobrist_calculate`, `octopus_uci_loop`). `camelCase` and `PascalCase` are strictly prohibited.
* **Include Path Flatness**: Include directives MUST NOT contain relative folder paths (e.g., `#include "chess_setup.h"` rather than `#include "../include/chess_setup.h"`).
* **String Catalog Compliance**: Raw user-facing strings, CLI help strings, and UCI diagnostic output lines MUST be routed through the centralized string catalog (`src/strings.h` / `src/strings.c`) using `msg_id_t` identifiers.

---

## 2. Four-Phase Operational Architecture of Layer 7

Layer 7 is partitioned into four distinct, logical sub-phases to ensure modular development, immediate interactive verifiability, and strict structural isolation:

```text
┌─────────────────────────────────────────────────────────────────────────┐
│              Layer 7: Engine Operational Control & Gateway              │
│ ┌─────────────────────────────────────────────────────────────────────┐ │
│ │ 7-a: Board State, Housekeeping Engine & Basic UCI Loop              │ │
│ │      (FEN Parsing/Export, 792-Key Zobrist, Edits, Clocks, Display)  │ │
│ ├─────────────────────────────────────────────────────────────────────┤ │
│ │ 7-b: Search Kernel Protocol & Control Gateway                       │ │
│ │      (Async Reader Thread, Time Control, 'go' Command, PVs)         │ │
│ ├─────────────────────────────────────────────────────────────────────┤ │
│ │ 7-c: Database Probing Subsystem                                     │ │
│ │      (octo_book.bin mmap Reader, Syzygy Tablebases, Stage 0 Skips)   │ │
│ ├─────────────────────────────────────────────────────────────────────┤ │
│ │ 7-d: Integrated Engine Operational Modes                            │ │
│ │      (--selfplay Trajectory Harvester, --spsa In-Engine Tuner)     │ │
│ └─────────────────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────────────────┘
```

---

### Phase 7-a: Board State, Housekeeping Engine & Basic UCI Loop Infrastructure

#### Primary Responsibilities & Command Parser Mechanics
To eliminate downstream refactoring and enable immediate manual verification, Phase 7-a establishes both the core position state engine and the foundational interactive UCI command thread:

1. **Non-Blocking Reader Thread & Parser Baseline**:
   * Implements a background input thread polling `stdin` line-by-line (`fgets`) into stack-allocated line buffers without dynamic heap allocation (`malloc`/`free`).
   * Tokenizes commands in-place (`strtok_r`, `sscanf`) across `src/uci/uci.c`.
   * Standard UCI Handshake (`uci`, `isready`) outputs engine identifiers (`id name Octopus`, `id author`) and readiness checks via the centralized string catalog (`strings_print_msg`).

2. **Phase 7-a Command Support Matrix**:
   * `uci`: Responds with engine identity strings and `uciok`.
   * `isready`: Runs `octopus_board_check(brd)` and responds with `readyok`.
   * `position startpos [moves ...]`: Resets board and parses standard STARTPOS FEN.
   * `position fen <fen> [moves ...]`: Parses arbitrary FEN strings into `board_t` bitboards and `state_info_t` history frames.
   * `d` / `display`: Pretty-prints an 8x8 ASCII board layout, active color, FEN export string, 64-bit Zobrist key, halfmove clock, game ply, and `octopus_board_check()` integrity status.
   * `quit` / `exit`: Toggles atomic exit flag and terminates the command thread cleanly.

3. **FEN Parsing & Roundtrip Export**:
   * `octopus_fen_parse()` parses raw FEN strings into internal `board_t`, `state_info_t`, and `color_t` parameters.
   * `octopus_fen_export()` converts internal board state back into a standard FEN string buffer.

4. **792-Key Zobrist Signature Recalculation**:
   * `octopus_zobrist_calculate()` computes the complete 64-bit Zobrist signature from scratch across 792 static pseudo-random keys (768 piece-square keys, 16 castling keys, 8 en-passant file keys). Because OctoPSSP uses compile-time color specialization, no side-to-move key is present.

5. **Interactive Board Editing & Clock Accounting**:
   * `octopus_board_add_piece()`, `octopus_board_remove_piece()`, and `octopus_board_move_piece()` update piece bitboards, occupancies, line slices, attack bitboards, pin metadata, and Zobrist signatures synchronously.
   * `octopus_clock_update()` manages `halfmove_clock` (50-move rule plies) and calculates absolute `game_ply` from fullmove numbers and active side (`game_ply = (fullmove - 1) * 2 + (active_color == COLOR_BLACK ? 1 : 0)`).

#### Structural Integrity Contract (Pre-Condition Enforcement)
Before any `board_t` or `state_info_t` instance is passed down from Layer 7-a to Layer 4 move generation or Layer 6 search, it MUST be audited via `octopus_board_check(brd)`. The position MUST satisfy:
1. **Piece Disjointness**: `(brd->all_pieces_white & brd->all_pieces_black) == 0ULL`.
2. **Master Occupancy Union**: `brd->all_pieces == (brd->all_pieces_white | brd->all_pieces_black)`.
3. **King Uniqueness**: `popcount(brd->king_white) == 1` and `popcount(brd->king_black) == 1`.
4. **Rotated Line Slicing Synchronization**: `file_pieces`, `a1h8_pieces`, and `a8h1_pieces` MUST be 100% synchronized with `all_pieces` using `file_lomask`, `a1h8_lomask`, and `a8h1_lomask`.
5. **Attack & Pin Metadata Reconciliation**: `all_attacks_white`/`all_attacks_black`, `pinned_pieces`, and `pin_ray` array entries MUST be fully updated.

---

### Phase 7-b: Search Kernel Protocol & Control Gateway

#### Primary Responsibilities
* **Search Execution Hooking**: Expands the command parser established in 7-a with the `go`, `stop`, and `ponderhit` command handlers.
* **Time Management Allocation Parser**: Evaluates UCI `wtime`, `btime`, `winc`, `binc`, `movestogo`, `movetime`, `depth`, `nodes`, and `infinite` parameters to calculate search target limits.
* **Search Stack Frame Setup**: Initializes thread-local `SearchStack` history plies and invokes multi-threaded `octopssp_search()` workers across physical Zen 5 cores.
* **Triangular PV Stashing & Formatting**: Stashes thread-local triangular array Principal Variations (`pv_table[MAXDEPTH][MAXDEPTH]`) upon root iteration completions and formats standard UCI `info depth ... score cp ... pv ...` output.

---

### Phase 7-c: Database Probing Subsystem

#### Primary Responsibilities
* **Memory-Mapped Opening Book Reader**: `opening_book.c` maps `octo_book.bin` via `mmap` for instant $O(1)$ disk lookups using temperature-scaled move selection:
  $$P(\text{move}_i) = \frac{N_i^{1/\tau}}{\sum_j N_j^{1/\tau}}$$
* **Endgame Tablebase Probing**: Manages Syzygy WDL (Win/Draw/Loss) and DTZ (Distance-to-Zero) tablebase probe routing, state transformation, and LRU cache management.
* **Stage 0 Gateway Filtering**: Evaluates book skip conditions (`OwnBook == false`, `game_ply > book_depth`, root position `in_check == true`, or explicit search constraints) directly inside `uci.c` to achieve ~0.01 ms response latency without touching transposition memory.

---

### Phase 7-d: Integrated Engine Operational Modes (`--selfplay` & `--spsa`)

#### Primary Responsibilities
* **Self-Play Trajectory Harvester (`--selfplay`)**: Multi-threaded autonomous game generator running internal engine searches against each other using Layer 7-a position management and Layer 7-c databases. Streams structured binary position logfiles (`.binpack` position archives) to disk for downstream PyTorch QAT training.
* **In-Engine SPSA Parameter Tuner (`--spsa`)**: Simultaneous Perturbation Stochastic Approximation tuner executing matches directly within the engine runtime to optimize search heuristics (LMR reduction tables, Futility margins, SEE thresholds, MTD(f) step size `mtdf_step_delta`).

---

## 3. Cryptographic Verification & Audit Directives

All Layer 7 source files (`src/include/chess_setup.h`, `src/chess_setup.c`, `src/include/uci.h`, `src/uci/uci.c`, `src/books/*`, `src/training/*`) MUST adhere strictly to the cryptographic traceability protocol defined in `sha256_workflow_protocol.md`. Whenever documentation or code files are published to the Studio panel (`/workspace/out/`), the SHA-256 digest MUST be computed via active tool execution (`sha256sum <path>`) in that exact turn and reported verbatim.
