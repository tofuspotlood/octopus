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

### Layer 6 Search Function Invariant
* Main search functions (including `mtd_search`) MUST strictly be passed legal board positions to avoid recursive legality checking overhead.

### Zobrist Table Contract
* The Zobrist key structure strictly contains **792** unique 64-bit keys (due to perspective split eliminating side-to-move key requirement). References to 793 keys are incorrect.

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

---

## 5. Differential Debugging & Non-Speculation Directive

* **No Speculative Patching**: When perft node counts diverge or state assertions fire, agents MUST NOT guess or invent ad-hoc legality conditions.
* **Root-Branch Divide Diffing**: Perft discrepancies MUST be isolated by diffing the 48 root-move `perft_divide` node counts against canonical Stockfish tables to locate the exact branch divergence.
* **Deterministic Oracle Testing**: Higher layers (e.g., Layer 5 NNUE accumulators) MUST be verified using standalone differential fuzzers comparing incremental updates against full recomputation from scratch.
