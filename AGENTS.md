# AGENTS.md — Repository Guardrails & Operating Constraints for AI Coding Agents

> **Project:** Octopus Chess Engine / OctoPSSP Search Kernel  
> **Target Architecture:** AMD Zen 5 (`-march=znver5` / `-march=znver4`)  
> **Language Standard:** Plain C11 (`-std=c11`)  
> **Policy Enforcement:** Strict Immutability & Zero Non-Consented Refactoring

---

## ⚠️ ABSOLUTE PRIMARY DIRECTIVE: NO UNSOLICITED REFACTORING

**ALL AI CODING AGENTS (Aider, Cursor, Claude Code, Qwen, etc.) OPERATING IN THIS REPOSITORY MUST ADHERE TO THIS RULE WITHOUT EXCEPTION:**

> **DO NOT MAKE ANY CHANGES TO ANY FILE UNLESS EXPRESSLY INSTRUCTED TO DO SO IN THE CURRENT USER PROMPT OR TASK DIRECTIVE.**

- **Zero Unsolicited Edits:** Never modify, refactor, clean up, reformat, rename, relocate, or delete any file, function, variable, or comment that was not explicitly requested for modification.
- **Strict Scope Boundaries:** When given a specific task on target file(s) (e.g., editing `bitboards.c`), touch **ONLY** those specific target file(s). Do not touch headers, Makefile, types, specs, tests, or adjacent translation units unless explicitly directed.
- **No Defensive "Fixes" Outside Scope:** If an agent notices potential style issues, unused variables, or alternative design implementations in unassigned files, it **MUST NOT** attempt to fix or refactor them automatically. Report observations to the user in chat instead.

---

## 🏛️ ARCHITECTURAL & MICROARCHITECTURAL INVARIANTS

Every C source and header file in this codebase adheres to strict performance invariants tailored for instruction cache locality (L1i) and branch predictor stability on AMD Zen 5 hardware. Coding agents MUST preserve these invariants:

1. **Strict C11 Standard (`-std=c11`)**:
   - No C++ abstractions, classes, templates, STL containers, RTTI, or exceptions.
   - Use standard C11 types (`stdint.h`, `stdbool.h`) and alignment specifiers (`alignas(64)`).

2. **Compile-Time Color Specialization (Zero Runtime Branching)**:
   - **No side-to-move runtime conditional branching (`if (side == COLOR_WHITE)`) inside hot search or move generator routines.**
   - All color-dependent logic must be implemented via perspective-split functions (e.g., `_white` and `_black` suffixes).
   - Use the preprocessor macro DSL (`macro_utils.h`) and file re-inclusion pattern (`#include "pinrays.h"`, `#define PLAYER_COLOR ...`) to emit specialized routines without code duplication.

3. **Strict Memory Alignment & Cache Locality**:
   - Global bitboard lookup tables, attack arrays, shift/mask tables, and transposition table buckets must be **64-byte cache-line aligned** using `alignas(64)`.
   - No dynamic memory allocation (`malloc`/`free`) during search, move generation, or evaluation. All memory must be pre-allocated or stack-allocated within fixed frame structures (`state_info_t`).

4. **Hardware Intrinsic Primitives & Suffix Naming**:
   - Hardware intrinsics must be wrapped with the strict `octopssp_` prefix and explicit type/width suffixes (e.g., `octopssp_tzcnt_u64`, `octopssp_blsr_u64`, `octopssp_popcount_u64`, `octopssp_bitcount_u64`, `octopssp_bsf_u64`).
   - Bitboard slicing operations MUST use the precomputed zero-arithmetic line slicing macros (`RANK_VECTOR`, `FILE_VECTOR`, `A1H8_VECTOR`, `A8H1_VECTOR`) and branchless attack lookups (`GET_ROOK_ATTACKS`, `GET_BISHOP_ATTACKS`, `GET_QUEEN_ATTACKS`).

---

## 🛠️ AGENT OPERATING PROTOCOL (AIDER / CURSOR SPECIFICS)

When an AI coding agent is executed within this workspace, it must operate according to the following file-handling workflow:

### 1. File Access Segregation (`/read` vs `/add`)
- **Read-Only Context (`/read`)**: Architectural specifications (`architecture_overview.md`, `LAYER*.md`), layer headers (`types.h`, `bitboards.h`), macro templates (`macro_utils.h`), and reference documents must be opened as **READ-ONLY**. The agent must NEVER attempt to edit files opened via read-only context.
- **Write Targets (`/add`)**: Only the specific implementation translation unit(s) assigned for the current step (e.g., `src/octopssp/bitboards.c`) may be added as editable files.

### 2. Header Contract Compliance
- Headers (`types.h`, `bitboards.h`, etc.) define immutable structural contracts.
- Coding agents MUST NOT alter struct definitions, data types, function prototypes, or macro signatures in header files to make an implementation script compile easier. Fix the implementation script to conform to the header contract, not vice-versa.

### 3. Git & Build Discipline
- **No Unsanctioned Git Commands:** Coding agents must not execute destructive git commands (`git reset`, `git clean`, `git checkout .`, `git rebase`).
- **No Unnecessary Dependency Additions:** Do not introduce external libraries, third-party C headers, or non-standard build flags without explicit user approval.
- **Clean Diff Output:** Ensure generated code matches existing formatting, indentation (4 spaces), and code structure. Do not churn code formatting on untouched lines.

---

## 📌 SUMMARY FOR CODING AGENTS

```text
+-----------------------------------------------------------------------+
|  IF IT IS NOT EXPLICITLY ASKED FOR IN THE PROMPT -> DO NOT TOUCH IT!  |
|  IF A HEADER/SPEC IS READ-ONLY -> DO NOT MODIFY IT!                   |
|  IF A ROUTINE IS IN HOT SEARCH -> NO RUNTIME BRANCHING (USE DSL)!    |
|  PRESERVE 64-BYTE ALIGNMENT & C11 HARDWARE INTRINSIC INVARIANTS!      |
+-----------------------------------------------------------------------+
```
