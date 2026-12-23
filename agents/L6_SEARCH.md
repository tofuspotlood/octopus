# Layer 6 (Search Subsystem & MTD(f) Zero-Window Driver) Architectural Directives & Specification Stub

## Executive Overview
This document defines the binding architectural invariants, memory layout contracts, mutual recursion call graphs, and heuristic pruning directives for Layer 6 (Search Kernel & MTD(f) Execution Subsystem) of the OctoPSSP search engine and Octopus ecosystem. Layer 6 sits at the apex of the core search kernel, coordinating lower layers (Layers 1–5) to execute high-throughput, zero-window MTD(f) game-tree traversals. All human developers and AI coding agents working on `src/octopssp/include/search.h`, `src/octopssp/search.c`, and related templates MUST follow these guardrails strictly without exception.

---

## 1. Core Layer 6 Architectural Invariants & Contracts

### Lower-Layer Immutability & One-Way Dependency Rule
* **Layers 1–5 Strict Freeze**: Layers 1–5 (`types.h`, `bitboards.*`, `tt.*`, `qtt.*`, `movegens.*`, `moves.*`, `eval.*`) are strictly FROZEN.
* **Zero Retroactive Modifications**: Layer 6 code MUST NOT add parameters, struct fields, or conditional checks into lower-layer header or source files.
* **Include Path Flatness**: All headers MUST be included using flat filenames without directory paths (e.g., `#include "search.h"`, `#include "eval.h"`, `#include "tt.h"`, `#include "types.h"`).

### Pre-Condition Legality Guarantee
* **100% Legal Input Board Position Contract**: `mtd_search_white` and `mtd_search_black` MUST strictly receive 100% legal input board positions (`board_t`).
* **Zero Legality Checks on Critical Path**: Layer 6 operates strictly under the guarantee that caller functions validate state integrity prior to entry. Adding defensive legality checks, bounds checking, or king attack checks inside hot search recursion loops is strictly PROHIBITED.

### C11 Naming & Identifier Standards
* **Identifier Syntax**: All functions, variables, structures, macros, and types MUST strictly use `snake_case` (e.g., `octopssp_mtd_search`, `pv_slot_t`, `search_stack_t`). `camelCase` and `PascalCase` are prohibited.
* **Canonical Terminology**: The preprocessor compile-time color duplication pattern MUST be referred to strictly as **Perspective Split**. Deprecated terms (`color segregation`, `parallel split-staged`, `color partitioning`) MUST NOT be used.

---

## 2. Compile-Time Perspective-Split Call Graph (`mtd_search_tmpl.h`)

### Preprocessor Expansion Architecture
Layer 6 search drivers eradicate dynamic runtime side-to-move branching by compiling dual execution graphs for White and Black via template re-inclusion of `src/octopssp/templates/mtd_search_tmpl.h`.

```c
/* =========================================================================
 * src/octopssp/templates/mtd_search_tmpl.h - Layer 6 MTD(f) Search Template
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

int16_t PLAYER(octopssp_mtd_search)(board_t* brd, state_info_t* st, search_stack_t* ss, int16_t beta, int depth) {
    /* 1. Terminal Leaf Context (Depth <= 0): Hand off to Perspective-Split NNUE */
    if (depth <= 0) {
        return PLAYER(octopssp_eval_position)(brd, st);
    }

    /* 2. Early Node Draw Check (50-Move Rule & Search Stack Repetition) */
    if (ss->ply > 0 && octopssp_is_draw(brd, st, ss->ply)) {
        return SCORE_DRAW;
    }

    /* 3. Layer 3 Transposition Table Probe */
    uint64_t zobrist_key = st->zobrist;
    tt_entry_t tt_entry;
    bool tt_hit = PLAYER(octopssp_tt_probe)(zobrist_key, &tt_entry);

    if (tt_hit && tt_entry.depth >= depth) {
        if (tt_entry.bound == BOUND_EXACT) return tt_entry.score;
        if (tt_entry.bound == BOUND_LOWER && tt_entry.score >= beta) return tt_entry.score;
        if (tt_entry.bound == BOUND_UPPER && tt_entry.score < beta) return tt_entry.score;
    }

    /* 4. Layer 4 Stage 1 MovePicker Setup */
    move_picker_t picker;
    PLAYER(octopssp_movepicker_init)(&picker, brd, st, tt_hit ? tt_entry.move : MOVE_NONE);

    move_t move;
    int legal_searched = 0;
    int16_t best_score = -SCORE_INFINITE;
    move_t best_move = MOVE_NONE;

    /* 5. On-Demand Lazy Move Loop (Emits 1 Move at a Time via Computed GOTOs) */
    while ((move = PLAYER(octopssp_movepicker_next)(&picker, brd, st)) != MOVE_NONE) {
        state_info_t next_st;
        octopssp_state_init(&next_st);
        next_st.previous = st;

        /* Execute State Transition */
        PLAYER(octopssp_make_move)(brd, move, &next_st);

        /* Mutually Recurse into Opposing Color with Zero-Window Bounds [-(beta-1), -beta] */
        int16_t score = -OPPONENT(octopssp_mtd_search)(brd, &next_st, ss + 1, -(beta - 1), depth - 1);

        PLAYER(octopssp_unmake_move)(brd, move, &next_st);

        legal_searched++;

        if (score > best_score) {
            best_score = score;
            best_move = move;
        }

        /* Stage 1 / Stage 2 Beta Cutoff */
        if (score >= beta) {
            PLAYER(octopssp_tt_store)(zobrist_key, move, score, depth, BOUND_LOWER);
            return score;
        }
    }

    /* 6. Checkmate vs. Stalemate Handling on Generator Exhaustion */
    if (legal_searched == 0) {
        if (st->checkers != 0ULL) {
            return -SCORE_MATE + ss->ply;
        }
        return SCORE_DRAW;
    }

    PLAYER(octopssp_tt_store)(zobrist_key, best_move, best_score, depth, BOUND_UPPER);
    return best_score;
}
```

---

## 3. Triangular PV Table Memory Layout & Unwinding Mechanics

### Thread-Local Stack Structure
To achieve complete thread isolation during Lazy SMP search without atomic locking or false cache-line sharing, the Principal Variation (PV) is tracked via a stack-allocated triangular matrix inside `search_stack_t`:

```c
#define MAX_SEARCH_DEPTH 64

typedef struct {
    uint8_t  from_sq;
    uint8_t  to_sq;
    int16_t  score;
} pv_slot_t;

typedef struct {
    pv_slot_t pv_table[MAX_SEARCH_DEPTH][MAX_SEARCH_DEPTH];
    uint8_t   pv_length[MAX_SEARCH_DEPTH];
    uint16_t  killer[MAX_SEARCH_DEPTH][2];
    int16_t   history[2][64][64];
    int       ply;
} search_stack_t;
```

### Unwinding Mechanics & Transposition Table Immunity
1. **Node Initialization**: Upon entering a search node at `ply`, reset `pv_length[ply] = 0`.
2. **Child Line Copying**: When a move `m` improves the best score or satisfies the zero-window test ($\ge \beta$):
   * `pv_table[ply][0]` is set to `m`.
   * `memcpy(&pv_table[ply][1], &pv_table[ply + 1][0], pv_length[ply + 1] * sizeof(pv_slot_t));`
   * `pv_length[ply] = pv_length[ply + 1] + 1;`
3. **TT Overwrite Immunity**: Because moves are unwound directly through stack memory, the root PV is 100% immune to Transposition Table eviction, generation decay, or lockless XOR overwrites.

---

## 4. 4-Stage MovePicker Integration & Heuristic Seeding

### Seeding MovePicker State Machine
Layer 6 seeds candidate move priorities into Layer 4's `move_picker_t` structure across 4 distinct search stages:

* **Stage 1 (Primary PV / TT Move)**: High-probability candidate retrieved from Layer 3 (`tt_entry.move`).
* **Stage 2 (Tactical Captures & Promotions)**: Dispatched on demand; evaluated with Static Exchange Evaluation (SEE) filtering.
* **Stage 3 (Quiet Moves, Killer Slots & History Heuristic)**:
  * **2 Killer Slots per Ply**: `killer[ply][0]` and `killer[ply][1]` store non-capture moves that caused beta cutoffs at the same ply.
  * **Butterfly History Table**: `history[color][from_sq][to_sq]` tracks quiet move success across the tree.
  * **Gravity Update Formula**: On a quiet beta cutoff at depth `d`, update history scores with depth-squared bonuses ($\Delta = d^2$):
    $$\text{history}_{\text{new}} = \text{history}_{\text{old}} + \Delta - \frac{\text{history}_{\text{old}} \cdot |\Delta|}{16384}$$

---

## 5. Pruning, Reduction, and Extension Directives

### Null-Move Pruning (NMP)
* **Pre-conditions**: Active player is not in check (`st->checkers == 0`), static evaluation exceeds beta ($\text{eval} \ge \beta$), position contains non-pawn material (`st->non_pawn_key != 0`), and `plies_from_null > 0`.
* **Reduction Factor**: $R = 3 + \lfloor \text{depth} / 6 \rfloor$.
* **Execution**: Make null move, decrement depth by $R+1$, and run zero-window scout search.

### Late Move Reductions (LMR)
* **Pre-conditions**: Applied strictly in Stage 3 quiet move loops when `legal_searched >= 3` and `depth >= 3`.
* **Reduction Shift**:
  $$R_{\text{LMR}} = \text{lmr\_table}[\text{depth}][\text{searched\_count}] - \frac{\text{history}[c][from][to]}{8192}$$
* **Re-Search Safety**: If a reduced search fails high ($\text{score} \ge \beta$), re-search immediately at full depth $\text{depth} - 1$.

### Futility & Delta Pruning
* **Futility Pruning**: At depth 1, if $\text{static\_eval} + \text{futility\_margin} < \beta$, skip non-capture quiet move generation.
* **Delta Pruning (Stage 4 Quiescence)**: If $\text{static\_eval} + \text{captured\_piece\_value} + \text{delta\_margin} < \alpha$, prune tactical captures that cannot restore material parity.

---

## 6. Stateful Draw Detection & Terminal Node Handling

### Pre-Move Entry Draw Checks (`octopssp_is_draw`)
1. **50-Move Rule**: If `st->halfmove_clock >= 100`, return draw score (`SCORE_DRAW = 0`).
2. **Search Stack Repetition**: Scan backward along the `state_info_t` stack by 2-ply increments (`st->previous->previous`). If a matching `zobrist` key is encountered within `st->halfmove_clock` plies, return draw score (`SCORE_DRAW = 0`) immediately to prevent infinite search cycles.

### Terminal Generator Exhaustion
When `move_picker_next` returns `MOVE_NONE` and `legal_searched == 0`:
* **Checkmate**: `(st->checkers != 0ULL)` $\longrightarrow$ Return `-SCORE_MATE + ss->ply`.
* **Stalemate**: `(st->checkers == 0ULL)` $\longrightarrow$ Return `SCORE_DRAW`.

---

## 7. Thread-Safety, Lazy SMP, and UCI Control Gateway Handoff

### Thread-Local Stack Isolation
* Each search thread in Lazy SMP allocates its own `search_stack_t` frame on its thread-local execution stack, eliminating mutex locks and inter-thread cache line false sharing.

### UCI Iteration Checkpointing & Time Abort
* Upon completing an iterative deepening depth $D$, copy `pv_table[0]` and `pv_length[0]` to `completed_root_pv` stashing memory.
* If a search at depth $D+1$ is aborted mid-tree via UCI `stop` or time-control flags, emit `completed_root_pv` from depth $D$ to prevent emitting corrupted or truncated PV lines.

---

## 8. Open Design Questions & Unresolved Specifications

The following engineering decisions must be finalized in `L6_SEARCH.md` prior to code assembly:

1. **MTD(f) Zero-Window Pass Convergence Limit**: Defining the exact termination threshold for bounds narrowing ($\text{upperbound} - \text{lowerbound} \le \text{THRESHOLD}$) and step quantization dampening.
2. **Quiescence Search Stand-Pat Mechanics (`qsearch`)**: Finalizing `qsearch_white` / `qsearch_black` template structure, in-check evasion handling, and QTT spillover probing contracts.
3. **Lazy SMP Work-Stealing & Helper Depth Offset**: Defining helper thread depth variations (e.g. depth offsets $D+1$, $D+2$) to maximize Lazy SMP tree diversification.
4. **Time Control Heuristic Parameters**: Defining move overhead allocation, optimum vs. maximum time limits, and node-count polling intervals for `uci_should_stop()`.
