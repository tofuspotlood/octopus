# AGENTS.md — Repository Guardrails & Engineering Directives

## Executive Overview
This document serves as the authoritative, binding directive for all human developers and AI coding agents working on the **Octopus Ecosystem / OctoPSSP Search Kernel**. All structural invariants, coding conventions, layer boundaries, and workflow audit rules defined herein MUST be followed strictly without exception.

---

## 1. Naming & Terminology Standards

### Project & Subsystem Naming
* **OctoPSSP**: An acronym for *Octo (8-way) Perspective Split Staged Probing*, mirroring the architecture of the core search kernel. When appropriate in context, *Probing* may be referred to as *PVS*.
* **Perspective Split**: The canonical term describing color-segregated compile-time preprocessor expansion. Deprecated terms such as *parallel split-staged*, *color partitioning*, or *color segregation* MUST NOT be used in code or documentation.

---

## 2. C11 Code Formatting & Style Standards

* **Identifier Syntax**: All types, variables, functions, constants, macros, and enum fields MUST strictly use `snake_case` (e.g., `octopssp_make_move`, `board_t`, `state_info_t`). `camelCase` and `PascalCase` are prohibited.
* **Include Path Flatness**: Header and template includes MUST NOT contain relative folder paths (e.g., use `#include "types.h"` rather than `#include "../types.h"` or `#include "octopssp/include/types.h"`). Include directories are managed by the build system.
* **Template Suffix Standardization**: All template headers under `src/octopssp/templates/` MUST use the `_tmpl.h` suffix (e.g., `makemove_tmpl.h`, `unmakemove_tmpl.h`). Deprecated `_impl.h` suffixes MUST NOT be used.
* **String Management**: Raw plain-text literals MUST NOT be embedded directly in engine code. Follow the string management framework as defined in the *String Management Overview* specification. (Unit test suites and offline tools are exempt).

---

## 3. Core Architectural Contracts & Layer Boundaries

### Layer 1 & Layer 2 Domain Separation & Module Scope Contract
* **Layer 1 Scope (Datatypes, History Stack & Macro DSL)**: Layer 1 (`src/include/types.h`, `src/octopssp/include/state_info.h`, `src/octopssp/macro_utils.h`) defines foundational primitive scalar aliases, fixed-width enumerations, search stack history frames (`state_info_t`), deferred NNUE change logs (`dirty_log_t`), and perspective token-concatenation macros. Layer 1 MUST NOT contain board manipulation or piece placement logic and MUST have ZERO dependencies on Layer 2 or higher headers.
* **Layer 2 Scope (Bitboards, PRNG, Zobrist Hashes & Chess Helpers)**: Layer 2 (`src/octopssp/include/bitboards.h`, `src/octopssp/bitboards.c`, `src/include/prng.h`, `prng.c`, `src/octopssp/include/zobrist.h`, `zobrist.c`, `src/include/chess.h`, `src/chess.c`) encompasses 64-bit hardware bit manipulation intrinsics, zero-arithmetic rotated line-slicing vectors, 64-bit PRNG, 792 Zobrist keys, AND general chess board helpers (`octopus_board_clear`, `octopus_board_set_piece`, `octopus_board_update_attacks`, `octopus_board_update_pins`, `octopus_board_check`, `octopus_chess_parse_fen`, `octopus_get_oriented_piece_and_sq`). All board helper routines consuming bitboard operations, attack lookups, or line slicing belong strictly to Layer 2 to guarantee one-way top-down compilation hierarchy discipline.

### Layer 4 Pure State Machine Contract
* **Strict Legal Board Position Invariant**: `octopssp_make_move` and `octopssp_unmake_move` MUST strictly receive 100% legal input board positions.
* **Generalized Parameter & Pre-Condition Contract (Zero Critical-Path Bounds-Checking)**: Layer 4 functions serve as the raw computational engine of OctoPSSP (the F1 engine driving the search kernel). To maintain maximum execution throughput, Layer 4 MUST NOT perform parameter validation, bounds-checking, or sanity checks along its critical path. Layer 4 routines operate strictly on the guarantee that all input arguments—including scalar parameters, pointers to structures, `board_t` instances, and PACKED move bitfields (e.g., `from` and `to` square indices)—have been explicitly verified for structural correctness, domain validity, and completeness by caller layers *before* `octopssp_make_move` (or any Layer 4 routine) is invoked. Specifically, PACKED move square indices MUST map strictly to valid 0–63 board squares prior to entry, eliminating unnecessary conditional branching and bounds checks on Layer 4's critical path.
* **Zero Legality Logic in Layer 4**: `makemove_tmpl.h`, `unmakemove_tmpl.h`, and `moves.c` are restricted exclusively to executing pure bitboard state transitions (XOR updates, rotated line-slicing maps, Zobrist updates, castling rights mask updates, and NNUE `dirty_log` entries).
* **Prohibited Constructs in Layer 4**: `makemove_tmpl.h` MUST NOT contain check validations, pin ray calculations, King attack checks, or King capture handlers.
* **Layer 4 Freeze Rule**: If Layer 4 passes 100% of its dedicated unit test suite (`test_moves.c`, `test_bitboards.c`), Layer 4 source files are **FROZEN**. Any perft or search failure MUST be diagnosed and resolved in the caller code (`test_perft.c` or Layer 5/6 search dispatch), NEVER by modifying Layer 4.
* **Static Verification Gate**: Before proposing any modification to Layer 4, the following check MUST return zero matches:
  ```bash
  grep -E "leaves_king_in_check|in_check|checkers|king_attacks|PIECE_TYPE_KING" src/octopssp/templates/makemove_tmpl.h
  ```

### Caller-Side Pre-Condition & `board_t` Structural Integrity Contract (Layer 5/6 Handoff Specification)
To uphold domain separation, higher layers (Layer 5 Evaluation, Layer 6 Search Dispatch, and Test Drivers like `test_perft.c`) MUST guarantee that every `board_t` instance, `state_info_t` frame, and scalar `move_t` parameter passed down to Layer 4 satisfies the following exhaustive structural criteria *prior* to calling `octopssp_make_move` or invoking MovePicker generators:

1. **Dual-Perspective Piece Disjointness & Occupancy Integrity**:
   - Friendly and opposing piece bitboards MUST be strictly disjoint: `(brd->PLAYER(all_pieces) & brd->OPPONENT(all_pieces)) == 0ULL`.
   - Master occupancy parity: `brd->all_pieces == (brd->PLAYER(all_pieces) | brd->OPPONENT(all_pieces))`.
   - Color piece bitboard unions MUST equal player occupancies: `brd->PLAYER(all_pieces) == (brd->PLAYER(pawns) | brd->PLAYER(knights) | brd->PLAYER(bishops) | brd->PLAYER(rooks) | brd->PLAYER(queens) | brd->PLAYER(king))`.
   - Exactly one King bit set per side: `octopssp_popcount_u64(brd->white_king) == 1` and `octopssp_popcount_u64(brd->black_king) == 1`.

2. **Rotated Line-Slicing Occupancy Synchronization**:
   - `file_pieces`, `a1h8_pieces`, and `a8h1_pieces` MUST be 100% synchronized with `all_pieces` across all 64 squares using zero-arithmetic line slicing masks (`file_lomask`, `a1h8_lomask`, `a8h1_lomask`).

3. **Dual-Perspective Attack Coverage & Pin Metadata**:
   - `brd->PLAYER(all_attacks)` and `brd->OPPONENT(all_attacks)` MUST be updated to reflect valid piece coverage.
   - `st->pinned_pieces` and `st->pin_ray` MUST be calculated at node entry prior to pseudo-legal move dispatch.
   - `st->checkers` MUST accurately reflect enemy pieces directly attacking the active player's King.

4. **Scalar 16-Bit PACKED Move Bitfield Boundaries**:
   - `UNPACK_MOVE_FROM(move)` in [0, 63] (SQ_A1 to SQ_H8).
   - `UNPACK_MOVE_TO(move)` in [0, 63] (SQ_A1 to SQ_H8).
   - `UNPACK_MOVE_FROM(move) != UNPACK_MOVE_TO(move)`.
   - `(1ULL << UNPACK_MOVE_FROM(move)) & brd->PLAYER(all_pieces) != 0ULL` (Origin square MUST hold an active friendly piece).
   - `(1ULL << UNPACK_MOVE_TO(move)) & brd->PLAYER(all_pieces) == 0ULL` (Destination square MUST NOT hold a friendly piece; zero self-captures).
   - Move does NOT capture an enemy King (`UNPACK_MOVE_TO(move) != _tzcnt_u64(brd->OPPONENT(king))`).
   - Move does NOT leave or place the active player's King in check (`leaves_king_in_check == false`).

5. **State Info & Zobrist Synchronization**:
   - `st->zobrist` MUST match the exact 64-bit Zobrist hash across all 792 static keys for the current board state.
   - `st->previous` MUST point to a valid parent ply state frame on the search stack.

### Test Harness Responsibility & Tested-Code Non-Poisoning Contract
* **Strict Separation of Test vs. Tested Responsibility**: The codebase being tested (e.g., Layer 4 `make_move`) MUST NEVER be polluted, modified, or equipped with defensive scaffolding to check whether it is being tested properly by a test harness or caller module.
* **No Defensive Poisoning for Test Harness Deficiencies**: If a test harness (such as `test_perft.c` or a unit test runner) fails to properly execute initialization or setup routines (such as omitting `octopssp_prep_stage2_movegens` / `octopssp_prep_stage3_movegens`), resulting in invalid state or pseudo-legal move generation (e.g., emitting King captures), modifying `make_move` to handle King captures or invalid moves is strictly PROHIBITED.
* **Mandatory Test Harness Audit**: When state desynchronizations, assertions, or unexpected inputs occur during test execution, developer and AI coding agents MUST cross-examine and fix the test harness setup (`test_perft.c` driver loops, setup calls, and caller pre-conditions) rather than altering the tested module.

### Universal Lower-Layer Immutability & Architectural Reassessment Directive
* **Lower-Layer Immutability Invariant**: When developing or refactoring code within a given layer $N$ in the 7-layer compilation hierarchy (Layers 1–7), all underlying dependency layers ($1 \dots N-1$) MUST be assumed strictly **FROZEN**. Higher-level features, helper routines, or state transformations MUST be implemented within the higher layer requiring them, without retro-fitting new parameters, state checks, or conditional logic into lower-layer headers or implementation files.
* **Architectural Reassessment Gate**: If implementing a required capability strictly within higher layer $N$ forces an anti-pattern, causes duplicate state calculations, or introduces severe performance penalties, direct modification of lower layers ($1 \dots N-1$) is strictly PROHIBITED until a formal **Architectural Reassessment Proposal** is submitted and approved. Lower-layer modifications MUST be audited against microarchitectural invariants (L1i cache footprint, register allocation, zero-branching contracts, and dedicated unit test suite parity) before approval.

### Layer 6 Search Function Invariant
* Main search functions (including `mtd_search`) MUST strictly be passed legal board positions to avoid recursive legality checking overhead.

### Layer 6 Negamax Return Sign Inversion Guardrail
* **Caller-Side Negation Mandate**: All recursive zero-window search calls MUST strictly enforce standard caller-side sign negation:
  ```c
  int16_t score = -OPPONENT(octopssp_mtd_search)(brd, &next_st, ss + 1, -(beta - 1), depth - 1);
  ```
* **Callee-Side Return Sign Inversion Strictly Forbidden**: Inverting return values prior to function return inside `mtd_search_tmpl.h`, Stage 4 qsearch, or helper templates (e.g., `return -best_score`, `return -tt_score`) is strictly **PROHIBITED**.
* **TT & Return Value Perspective Parity**: All node exit points (`return best_score;`, `return tt_score;`, `return SCORE_DRAW;`, `-SCORE_MATE + ss->ply`) MUST return scores in the active node's local perspective. This guarantees exact 1:1 mathematical parity between the score stored in Transposition Tables (`TT_White`/`TT_Black`) and the score returned to the caller.

### Zobrist Table Contract
* The Zobrist key structure strictly contains **792** unique 64-bit keys (due to perspective split eliminating side-to-move key requirement). References to 793 keys are incorrect.

### Layer 7 Documentation & Protocol Synchronization Invariant
* **Single Source of Truth Maintenance**: `uci-protocol-and-octopus-commands.md` serves as the authoritative interface reference for all supported UCI commands, engine options, extended console parameters, and CLI operational flags.
* **Mandatory Parity Rule**: Whenever a human developer or AI coding agent adds, modifies, deprecates, or alters any UCI command handler (`src/uci/uci.c`), engine option registration (`src/uci/uci_options.c`), or CLI flag (`src/octopus.c`), they MUST update `uci-protocol-and-octopus-commands.md` in the exact same turn.
* **Strict Implementation-Only Invariant**: `uci-protocol-and-octopus-commands.md` MUST strictly catalog only commands, options, and features that are fully implemented and functional in the active compilation baseline. Unimplemented stubs, future specifications, or un-hooked features MUST be omitted until their C11 implementation is completed.
* **Taxonomy & Standard Compliance Integrity**: A clear taxonomy separation MUST be preserved between `[Native UCI]` standard protocol elements and `[Octopus Extension]` custom options, interactive console commands, and CLI execution flags.

---

## 4. SHA-256 Workflow & Traceability Protocol

All development, artifact generation, and CI/CD audit flows MUST strictly adhere to the **`sha256_workflow_protocol.md`** specification:

### Makefile Clean Target Hashing
* GNU Make `clean` target automatically computes SHA-256 checksums across all `.c` and `.h` files under `src/` and `tests/` before clearing build directories.

### Studio Artifact Pre-Flight Verification
* Whenever a source file, header, script, or documentation file is placed into the Studio panel (`/workspace/out/`):
  1. The author/agent MUST compute its 64-character SHA-256 digest (`sha256sum <path>`).
  2. The digest MUST be posted directly in the chat notification alongside the artifact upload.
  3. **Tool-Execution Prerequisite**: An agent MUST NEVER state or predict a SHA-256 checksum from memory or context. Prior to outputting any hash in chat, the agent MUST execute `sha256sum` via sandbox tool call (`execute_command`) in that exact turn and copy the stdout verbatim. Stating a SHA-256 digest without active tool execution in the same turn is an explicit protocol violation.
* Maintenance tasks MUST verify a **three-point parity match**:
  $$\text{Chat Post Digest} \equiv \text{Downloaded Local File Digest} \equiv \text{Make Clean Log Digest}$$

### Studio Artifact Naming & Git Parity Invariant
* **Exact Filename Alignment (No `-v*` Suffixes)**: All file artifacts published to the Studio panel (`/workspace/out/`) MUST use exact, unversioned filenames matching their corresponding source files in the local repository build environment (e.g., `AGENTS.md`, `L7_OPS-UCI.md`, `uci.c`, `uci-protocol-and-octopus-commands.md`). Explicit version suffixes such as `-v2`, `-v3`, or `-v4` MUST NOT be appended to filenames, as they conflict with local git version control tracking. The latest build output file in the notebook sources provides the canonical baseline for filename alignment.

---

## 5. Differential Debugging & Non-Speculation Directive

* **No Speculative Patching**: When perft node counts diverge or state assertions fire, agents MUST NOT guess or invent ad-hoc legality conditions or defensive code inside lower-level modules.
* **Root-Branch Divide Diffing**: Perft discrepancies MUST be isolated by diffing the 48 root-move `perft_divide` node counts against canonical Stockfish tables to locate the exact branch divergence.
* **Deterministic Oracle Testing**: Higher layers (e.g., Layer 5 NNUE accumulators) MUST be verified using standalone differential fuzzers comparing incremental updates against full recomputation from scratch.
