# 4-Stage MovePicker \& LSB Dispatch Matrix: Technical Specification

## 1\. Executive Summary \& Architectural Philosophy

In **OctoPSSP** (the core search engine kernel of the **Octopus** ecosystem), move selection is driven by a stack-allocated, stateful `move_picker_t` (`MovePicker<C>`) state machine parameterized by color.

Rather than generating and array-sorting moves in bulk, or evaluating heavy `switch-case` comparison trees, **OctoPSSP** dispatches micro-generators on demand using a 64-bit availability mask (`generator_bitfield`).

By applying single-cycle hardware trailing-zero count intrinsics (`_tzcnt_u64`), the dispatcher extracts candidate sub-generators in $O(1)$ time, jumping directly into precompiled function pointer arrays (`white_gen_routines` / `black_gen_routines`) without branch predictor overhead.

\---

## 2\. Dispatch Mechanics \& Data Flow

Move generation and selection coordinate across three core data structures embedded within the ply-indexed search stack frame:

1. **`generator_bitfield` (`uint64_t`):** A 64-bit availability bitfield tracking active move generator categories.
2. **`GeneratorTable` (`gen_func\[63]`):** A precompiled array of 63 atomic sub-generator function pointers (`white_gen_routines` and `black_gen_routines`).
3. **State Machine Bitboard Cursors (`froms` \& `tos`):** Bitboards tracking active origin pieces (`froms`) and destination target squares (`tos`) for the currently executing micro-generator.

```text
    ┌─────────────────────────────────────────────────────────┐
    │  Active Generator Mask (state->generator_bitfield)      │
    │  \[ 0000 ... 00100000 ]  (e.g., Bit 5 Active)            │
    └────────────────────────────┬────────────────────────────┘
                                 │
                                 ▼  Hardware Trailing Zero Count (_tzcnt_u64)
    ┌─────────────────────────────────────────────────────────┐
    │  generator_index = _tzcnt_u64(active_mask)  -> Index 5  │
    └────────────────────────────┬────────────────────────────┘
                                 │
                                 ▼  O(1) Direct Pointer Jump
    ┌─────────────────────────────────────────────────────────┐
    │  GeneratorTable\[index](brd, state)                      │
    │  (Executes atomic routine, populates 'froms' \& 'tos')   │
    └────────────────────────────┬────────────────────────────┘
                                 │
                                 ▼  Atomic Square Selection (_tzcnt_u64 / _blsr_u64)
    ┌─────────────────────────────────────────────────────────┐
    │  Extract target square from 'tos', advance cursor       │
    │  If 'tos' \& 'froms' exhausted -> _blsr_u64(active_mask) │
    └─────────────────────────────────────────────────────────┘
```

### The $O(1)$ Dispatch Protocol

1. **Hardware Index Extraction:** `move_picker_next()` reads `generator_bitfield`. If non-zero, it invokes `_tzcnt_u64(generator_bitfield)` to extract the index of the highest-priority active generator in 1 CPU cycle.
2. **$O(1)$ Array Jump:** Using the integer index, the engine jumps directly to `white_gen_routines\[index]` or `black_gen_routines\[index]` without executing conditional guards or binary search ranges ($\\sim 6$ branches eliminated per lookup).
3. **Atomic Move Extraction:** The invoked micro-generator populates `froms` and `tos` bitboards. Destination squares are extracted via `_tzcnt_u64(tos)` and cleared via `_blsr_u64(tos)`.
4. **Generator Mask Reset:** When `tos == 0` and `froms == 0`, the sub-generator signals completion. The dispatcher clears that generator's bit from `generator_bitfield` via `_blsr_u64(active_mask)` and loops to fetch the next set bit.

\---

## 3\. BTB Indirect Branch Mitigation: Computed Gotos (`\&\&labels\[index]`)

While direct function pointer indexing (`white_gen_routines\[index](brd, state)`) is the default $O(1)$ dispatch implementation, rapidly switching function pointers across inner iterations can occasionally trigger Branch Target Buffer (BTB) indirect branch mispredictions on out-of-order CPU pipelines.

To eliminate function call prologue/epilogue overhead and protect BTB efficiency, **OctoPSSP** provides an inline computed gotos fallback (`goto \*labels\[index]`) inside specialized monolithic stage handlers:

```c
// INVARIANT: Computed Gotos Jump Table Fallback (BTB Misprediction Mitigation)
// Keeps execution inside a single translation unit frame, allowing local bitboard
// variables to remain pinned in CPU registers rather than spilling across call frames.

static inline void move_picker_dispatch_stage(board_t\* brd, move_picker_t\* picker) {
    static const void\* const labels\[63] = {
        \&\&lbl_gen_0,  \&\&lbl_gen_1,  \&\&lbl_gen_2,  \&\&lbl_gen_3,  \&\&lbl_gen_4,
        \&\&lbl_gen_5,  \&\&lbl_gen_6,  \&\&lbl_gen_7,  \&\&lbl_gen_8,  \&\&lbl_gen_9,
        /\* ... 10..61 ... \*/
        \&\&lbl_gen_62
    };

    uint64_t mask = picker->generator_bitfield;
    if (!mask) return;

    unsigned int index = _tzcnt_u64(mask);
    goto \*labels\[index];

lbl_gen_0:
    // Execute atomic micro-generator 0 (e.g. promote_white_pawns_black_queens)
    return;
/\* ... labels 1..62 ... \*/
lbl_gen_62:
    return;
}
```

\---

## 4\. The 4 Execution Stages

Move selection coordinates across four sequential search stages:

```text
┌─────────────────────────────────────────────────────────────────────────┐
│                    MTD(f) Zero-Window Search Call                       │
│                      (alpha = γ - 1,  beta = γ)                         │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│           Stage 1: PVS Candidate Zone (TT / Killer / History)           │
│  - Evaluates primary candidate move under active zero-window            │
│  - If score >= γ -> RETURN IMMEDIATELY! (Lazy Short-Circuit Cutoff)     │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │ (No Cutoff)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│          Stage 2: Tactical Loud Captures \& Equal Promotions             │
│  - Micro-generators 0..40 dispatched via MVV-LVA ordering              │
│  - Filtered by Static Exchange Evaluation (see_ge<C>(pos, move, 0))     │
│  - If score >= γ -> RETURN IMMEDIATELY!                                 │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │ (No Cutoff)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│              Stage 3: Strategic \& Quiet Piece Moves                     │
│  - Micro-generators 41..62 dispatched (Safe -> Neutral -> Open)         │
│  - Deduplicates moves previously searched in Stage 1                    │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │ (Depth d <= 0)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│              Stage 4: Quiescence \& Check Evasions                       │
│  - Stand-pat evaluation + SEE-filtered capture continuations            │
│  - Triggers perspective-split HalfKA NNUE leaf evaluation pipeline      │
└─────────────────────────────────────────────────────────────────────────┘
```

### Detailed Stage Breakdown

* **Stage 1 (PVS / PV Candidate Zone):** Evaluates mainline nodes ($d \\ge 1$). Probes hash moves from `TT_White` or `TT_Black` (or safe inter-table move seeding from `QTT_White` / `QTT_Black`), Killer slots, and History heuristics. The primary PV candidate move is searched first with the active zero-window $(\\gamma - 1, \\gamma)$.
* **Stage 2 (Tactical Loud Captures \& Equal Promotions):** Micro-generators `0..40` are dispatched using MVV-LVA (Most Valuable Victim - Least Valuable Attacker) ordering. Weak captures are filtered out using Static Exchange Evaluation (`see_ge<C>(pos, move, 0)`).
* **Stage 3 (Strategic \& Quiet Piece Moves):** Micro-generators `41..62` generate non-capturing pawn pushes and quiet piece steps (categorized into `Safe`, `Neutral`, and `Open` squares), deduplicating moves previously evaluated in Stage 1.
* **Stage 4 (Quiescence \& Check Evasions):** Triggered when nominal search depth $d \\le 0$ or `in_check == true`. Evaluates check evasions or stand-pat captures filtered by SEE, triggering deferred HalfKA NNUE leaf evaluation.

\---

## 5\. Master Sub-Generator Dispatch Tables (63 Atomic Routines)

Both `white_gen_routines\[63]` and `black_gen_routines\[63]` contain exactly **63 atomic sub-generators** (Indices 0..62), fitting cleanly inside a single 64-bit `uint64_t` availability mask (`generator_bitfield`):

```c
/\* src/octopssp/movegens.c - Master Sub-Generator Dispatch Tables for OctoPSSP \*/

#include "movegens.h"

/\* ========================================================================= \*/
/\* WHITE MOVE GENERATOR ROUTINES (Indices 0..62)                            \*/
/\* ========================================================================= \*/
gen_func white_gen_routines\[63] = {

    /\* STAGE 2: LOUD \& TACTICAL MOVES (Indices 0..40) \*/

    /\* 0-6: Winning \& Equal Pawn Promotions (Highest Value Forcing Lines) \*/
    promote_white_pawns_black_queens,
    promote_white_pawns_black_rooks,
    promote_white_pawns_black_bishops,
    promote_white_pawns_black_knights,
    promote_white_pawns_safe,
    promote_white_pawns_neutral,
    promote_white_pawns_open,

    /\* 7-12: MVV = Queen Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att_white_pawns_black_queens,
    att_white_knights_black_queens,
    att_white_bishops_black_queens,
    att_white_rooks_black_queens,
    att_white_queens_black_queens,    /\* Queen trade \*/
    att_white_kings_black_queens,

    /\* 13-18: MVV = Rook Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att_white_pawns_black_rooks,
    att_white_knights_black_rooks,
    att_white_bishops_black_rooks,
    att_white_rooks_black_rooks,      /\* Rook trade \*/
    att_white_queens_black_rooks,
    att_white_kings_black_rooks,

    /\* 19-24: MVV = Bishop Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att_white_pawns_black_bishops,
    att_white_knights_black_bishops,
    att_white_bishops_black_bishops,  /\* Bishop trade \*/
    att_white_rooks_black_bishops,
    att_white_queens_black_bishops,
    att_white_kings_black_bishops,

    /\* 25-30: MVV = Knight Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att_white_pawns_black_knights,
    att_white_knights_black_knights,  /\* Knight trade \*/
    att_white_bishops_black_knights,
    att_white_rooks_black_knights,
    att_white_queens_black_knights,
    att_white_kings_black_knights,

    /\* 31-37: MVV = Pawn Captures \& En Passant \*/
    att_white_pawns_black_pawns,      /\* Pawn trade \*/
    att_white_passing,                /\* En Passant Capture \*/
    att_white_knights_black_pawns,
    att_white_bishops_black_pawns,
    att_white_rooks_black_pawns,
    att_white_queens_black_pawns,
    att_white_kings_black_pawns,

    /\* 38-39: Castling Rights \*/
    mov_white_short_castle,
    mov_white_long_castle,

    /\* 40: Deferred Negative-SEE Tactical Moves \*/
    promote_white_pawns_sacrifice,

    /\* STAGE 3: STRATEGIC \& QUIET MOVES (Indices 41..62) \*/

    /\* 41-43: Quiet Pawns (Safe -> Neutral -> Open) \*/
    mov_white_pawns_safe,
    mov_white_pawns_neutral,
    mov_white_pawns_open,

    /\* 44-46: Quiet Knights (Safe -> Neutral -> Open) \*/
    mov_white_knights_safe,
    mov_white_knights_neutral,
    mov_white_knights_open,

    /\* 47-49: Quiet Bishops (Safe -> Neutral -> Open) \*/
    mov_white_bishops_safe,
    mov_white_bishops_neutral,
    mov_white_bishops_open,

    /\* 50-52: Quiet Rooks (Safe -> Neutral -> Open) \*/
    mov_white_rooks_safe,
    mov_white_rooks_neutral,
    mov_white_rooks_open,

    /\* 53-55: Quiet Queens (Safe -> Neutral -> Open) \*/
    mov_white_queens_safe,
    mov_white_queens_neutral,
    mov_white_queens_open,

    /\* 56-57: Quiet Kings (Safe -> Neutral) \*/
    mov_white_kings_safe,
    mov_white_kings_neutral,

    /\* 58-62: Quiet Sacrifices \*/
    mov_white_pawns_sacrifice,
    mov_white_knights_sacrifice,
    mov_white_bishops_sacrifice,
    mov_white_rooks_sacrifice,
    mov_white_queens_sacrifice
};

/\* ========================================================================= \*/
/\* BLACK MOVE GENERATOR ROUTINES (Indices 0..62)                            \*/
/\* ========================================================================= \*/
gen_func black_gen_routines\[63] = {

    /\* STAGE 2: LOUD \& TACTICAL MOVES (Indices 0..40) \*/

    /\* 0-6: Winning \& Equal Pawn Promotions (Highest Value Forcing Lines) \*/
    promote_black_pawns_white_queens,
    promote_black_pawns_white_rooks,
    promote_black_pawns_white_bishops,
    promote_black_pawns_white_knights,
    promote_black_pawns_safe,
    promote_black_pawns_neutral,
    promote_black_pawns_open,

    /\* 7-12: MVV = Queen Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att_black_pawns_white_queens,
    att_black_knights_white_queens,
    att_black_bishops_white_queens,
    att_black_rooks_white_queens,
    att_black_queens_white_queens,    /\* Queen trade \*/
    att_black_kings_white_queens,

    /\* 13-18: MVV = Rook Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att_black_pawns_white_rooks,
    att_black_knights_white_rooks,
    att_black_bishops_white_rooks,
    att_black_rooks_white_rooks,      /\* Rook trade \*/
    att_black_queens_white_rooks,
    att_black_kings_white_rooks,

    /\* 19-24: MVV = Bishop Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att_black_pawns_white_bishops,
    att_black_knights_white_bishops,
    att_black_bishops_white_bishops,  /\* Bishop trade \*/
    att_black_rooks_white_bishops,
    att_black_queens_white_bishops,
    att_black_kings_white_bishops,

    /\* 25-30: MVV = Knight Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att_black_pawns_white_knights,
    att_black_knights_white_knights,  /\* Knight trade \*/
    att_black_bishops_white_knights,
    att_black_rooks_white_knights,
    att_black_queens_white_knights,
    att_black_kings_white_knights,

    /\* 31-37: MVV = Pawn Captures \& En Passant \*/
    att_black_pawns_white_pawns,      /\* Pawn trade \*/
    att_black_passing,                /\* En Passant Capture \*/
    att_black_knights_white_pawns,
    att_black_bishops_white_pawns,
    att_black_rooks_white_pawns,
    att_black_queens_white_pawns,
    att_black_kings_white_pawns,

    /\* 38-39: Castling Rights \*/
    mov_black_short_castle,
    mov_black_long_castle,

    /\* 40: Deferred Negative-SEE Tactical Moves \*/
    promote_black_pawns_sacrifice,

    /\* STAGE 3: STRATEGIC \& QUIET MOVES (Indices 41..62) \*/

    /\* 41-43: Quiet Pawns (Safe -> Neutral -> Open) \*/
    mov_black_pawns_safe,
    mov_black_pawns_neutral,
    mov_black_pawns_open,

    /\* 44-46: Quiet Knights (Safe -> Neutral -> Open) \*/
    mov_black_knights_safe,
    mov_black_knights_neutral,
    mov_black_knights_open,

    /\* 47-49: Quiet Bishops (Safe -> Neutral -> Open) \*/
    mov_black_bishops_safe,
    mov_black_bishops_neutral,
    mov_black_bishops_open,

    /\* 50-52: Quiet Rooks (Safe -> Neutral -> Open) \*/
    mov_black_rooks_safe,
    mov_black_rooks_neutral,
    mov_black_rooks_open,

    /\* 53-55: Quiet Queens (Safe -> Neutral -> Open) \*/
    mov_black_queens_safe,
    mov_black_queens_neutral,
    mov_black_queens_open,

    /\* 56-57: Quiet Kings (Safe -> Neutral) \*/
    mov_black_kings_safe,
    mov_black_kings_neutral,

    /\* 58-62: Quiet Sacrifices \*/
    mov_black_pawns_sacrifice,
    mov_black_knights_sacrifice,
    mov_black_bishops_sacrifice,
    mov_black_rooks_sacrifice,
    mov_black_queens_sacrifice
};
```

\---

## 6\. Lazy Short-Circuiting Efficiency Under MTD(f)

Under Parallel Split-Staged MTD(f), every search call evaluates a tight zero-window null proposition ($

lpha = \\gamma - 1,eta = \\gamma$).

In a well-ordered search tree, Stage 1 (PV/TT Candidate Zone) produces a fail-high ($\\ge \\gamma$) on \~85–90% of nodes. When Stage 1 fails high, the node returns immediately. **Stages 2, 3, and 4 are never initialized, generated, or executed**, preserving maximum nodes-per-second (NPS) throughput across all 16 AMD Zen 5 worker threads.

