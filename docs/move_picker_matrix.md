# 4-Stage MovePicker \& LSB Dispatch Matrix: Technical Specification

## 1\. Executive Summary \& Architectural Philosophy

In **OctoPSSP** (the core search engine kernel of the **Octopus** ecosystem), move selection is driven by a stack-allocated, stateful `move\_picker\_t` (`MovePicker<C>`) state machine parameterized by color.

Rather than generating and array-sorting moves in bulk, or evaluating heavy `switch-case` comparison trees, **OctoPSSP** dispatches micro-generators on demand using a 64-bit availability mask (`generator\_bitfield`).

By applying single-cycle hardware trailing-zero count intrinsics (`\_tzcnt\_u64`), the dispatcher extracts candidate sub-generators in $O(1)$ time, jumping directly into precompiled function pointer arrays (`white\_gen\_routines` / `black\_gen\_routines`) without branch predictor overhead.

\---

## 2\. Dispatch Mechanics \& Data Flow

Move generation and selection coordinate across three core data structures embedded within the ply-indexed search stack frame:

1. **`generator\_bitfield` (`uint64\_t`):** A 64-bit availability bitfield tracking active move generator categories.
2. **`GeneratorTable` (`gen\_func\[63]`):** A precompiled array of 63 atomic sub-generator function pointers (`white\_gen\_routines` and `black\_gen\_routines`).
3. **State Machine Bitboard Cursors (`froms` \& `tos`):** Bitboards tracking active origin pieces (`froms`) and destination target squares (`tos`) for the currently executing micro-generator.

```text
    ┌─────────────────────────────────────────────────────────┐
    │  Active Generator Mask (state->generator\_bitfield)      │
    │  \[ 0000 ... 00100000 ]  (e.g., Bit 5 Active)            │
    └────────────────────────────┬────────────────────────────┘
                                 │
                                 ▼  Hardware Trailing Zero Count (\_tzcnt\_u64)
    ┌─────────────────────────────────────────────────────────┐
    │  generator\_index = \_tzcnt\_u64(active\_mask)  -> Index 5  │
    └────────────────────────────┬────────────────────────────┘
                                 │
                                 ▼  O(1) Direct Pointer Jump
    ┌─────────────────────────────────────────────────────────┐
    │  GeneratorTable\[index](brd, state)                      │
    │  (Executes atomic routine, populates 'froms' \& 'tos')   │
    └────────────────────────────┬────────────────────────────┘
                                 │
                                 ▼  Atomic Square Selection (\_tzcnt\_u64 / \_blsr\_u64)
    ┌─────────────────────────────────────────────────────────┐
    │  Extract target square from 'tos', advance cursor       │
    │  If 'tos' \& 'froms' exhausted -> \_blsr\_u64(active\_mask) │
    └─────────────────────────────────────────────────────────┘
```

### The $O(1)$ Dispatch Protocol

1. **Hardware Index Extraction:** `move\_picker\_next()` reads `generator\_bitfield`. If non-zero, it invokes `\_tzcnt\_u64(generator\_bitfield)` to extract the index of the highest-priority active generator in 1 CPU cycle.
2. **$O(1)$ Array Jump:** Using the integer index, the engine jumps directly to `white\_gen\_routines\[index]` or `black\_gen\_routines\[index]` without executing conditional guards or binary search ranges ($\\sim 6$ branches eliminated per lookup).
3. **Atomic Move Extraction:** The invoked micro-generator populates `froms` and `tos` bitboards. Destination squares are extracted via `\_tzcnt\_u64(tos)` and cleared via `\_blsr\_u64(tos)`.
4. **Generator Mask Reset:** When `tos == 0` and `froms == 0`, the sub-generator signals completion. The dispatcher clears that generator's bit from `generator\_bitfield` via `\_blsr\_u64(active\_mask)` and loops to fetch the next set bit.

\---

## 3\. BTB Indirect Branch Mitigation: Computed Gotos (`\&\&labels\[index]`)

While direct function pointer indexing (`white\_gen\_routines\[index](brd, state)`) is the default $O(1)$ dispatch implementation, rapidly switching function pointers across inner iterations can occasionally trigger Branch Target Buffer (BTB) indirect branch mispredictions on out-of-order CPU pipelines.

To eliminate function call prologue/epilogue overhead and protect BTB efficiency, **OctoPSSP** provides an inline computed gotos fallback (`goto \*labels\[index]`) inside specialized monolithic stage handlers:

```c
// INVARIANT: Computed Gotos Jump Table Fallback (BTB Misprediction Mitigation)
// Keeps execution inside a single translation unit frame, allowing local bitboard
// variables to remain pinned in CPU registers rather than spilling across call frames.

static inline void move\_picker\_dispatch\_stage(board\_t\* brd, move\_picker\_t\* picker) {
    static const void\* const labels\[63] = {
        \&\&lbl\_gen\_0,  \&\&lbl\_gen\_1,  \&\&lbl\_gen\_2,  \&\&lbl\_gen\_3,  \&\&lbl\_gen\_4,
        \&\&lbl\_gen\_5,  \&\&lbl\_gen\_6,  \&\&lbl\_gen\_7,  \&\&lbl\_gen\_8,  \&\&lbl\_gen\_9,
        /\* ... 10..61 ... \*/
        \&\&lbl\_gen\_62
    };

    uint64\_t mask = picker->generator\_bitfield;
    if (!mask) return;

    unsigned int index = \_tzcnt\_u64(mask);
    goto \*labels\[index];

lbl\_gen\_0:
    // Execute atomic micro-generator 0 (e.g. promote\_white\_pawns\_black\_queens)
    return;
/\* ... labels 1..62 ... \*/
lbl\_gen\_62:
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
│  - Filtered by Static Exchange Evaluation (see\_ge<C>(pos, move, 0))     │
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

* **Stage 1 (PVS / PV Candidate Zone):** Evaluates mainline nodes ($d \\ge 1$). Probes hash moves from `TT\_White` or `TT\_Black` (or safe inter-table move seeding from `QTT\_White` / `QTT\_Black`), Killer slots, and History heuristics. The primary PV candidate move is searched first with the active zero-window $(\\gamma - 1, \\gamma)$.
* **Stage 2 (Tactical Loud Captures \& Equal Promotions):** Micro-generators `0..40` are dispatched using MVV-LVA (Most Valuable Victim - Least Valuable Attacker) ordering. Weak captures are filtered out using Static Exchange Evaluation (`see\_ge<C>(pos, move, 0)`).
* **Stage 3 (Strategic \& Quiet Piece Moves):** Micro-generators `41..62` generate non-capturing pawn pushes and quiet piece steps (categorized into `Safe`, `Neutral`, and `Open` squares), deduplicating moves previously evaluated in Stage 1.
* **Stage 4 (Quiescence \& Check Evasions):** Triggered when nominal search depth $d \\le 0$ or `in\_check == true`. Evaluates check evasions or stand-pat captures filtered by SEE, triggering deferred HalfKA NNUE leaf evaluation.

\---

## 5\. Master Sub-Generator Dispatch Tables (63 Atomic Routines)

Both `white\_gen\_routines\[63]` and `black\_gen\_routines\[63]` contain exactly **63 atomic sub-generators** (Indices 0..62), fitting cleanly inside a single 64-bit `uint64\_t` availability mask (`generator\_bitfield`):

```c
/\* src/octopssp/movegens.c - Master Sub-Generator Dispatch Tables for OctoPSSP \*/

#include "movegens.h"

/\* ========================================================================= \*/
/\* WHITE MOVE GENERATOR ROUTINES (Indices 0..62)                            \*/
/\* ========================================================================= \*/
gen\_func white\_gen\_routines\[63] = {

    /\* STAGE 2: LOUD \& TACTICAL MOVES (Indices 0..40) \*/

    /\* 0-6: Winning \& Equal Pawn Promotions (Highest Value Forcing Lines) \*/
    promote\_white\_pawns\_black\_queens,
    promote\_white\_pawns\_black\_rooks,
    promote\_white\_pawns\_black\_bishops,
    promote\_white\_pawns\_black\_knights,
    promote\_white\_pawns\_safe,
    promote\_white\_pawns\_neutral,
    promote\_white\_pawns\_open,

    /\* 7-12: MVV = Queen Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att\_white\_pawns\_black\_queens,
    att\_white\_knights\_black\_queens,
    att\_white\_bishops\_black\_queens,
    att\_white\_rooks\_black\_queens,
    att\_white\_queens\_black\_queens,    /\* Queen trade \*/
    att\_white\_kings\_black\_queens,

    /\* 13-18: MVV = Rook Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att\_white\_pawns\_black\_rooks,
    att\_white\_knights\_black\_rooks,
    att\_white\_bishops\_black\_rooks,
    att\_white\_rooks\_black\_rooks,      /\* Rook trade \*/
    att\_white\_queens\_black\_rooks,
    att\_white\_kings\_black\_rooks,

    /\* 19-24: MVV = Bishop Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att\_white\_pawns\_black\_bishops,
    att\_white\_knights\_black\_bishops,
    att\_white\_bishops\_black\_bishops,  /\* Bishop trade \*/
    att\_white\_rooks\_black\_bishops,
    att\_white\_queens\_black\_bishops,
    att\_white\_kings\_black\_bishops,

    /\* 25-30: MVV = Knight Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att\_white\_pawns\_black\_knights,
    att\_white\_knights\_black\_knights,  /\* Knight trade \*/
    att\_white\_bishops\_black\_knights,
    att\_white\_rooks\_black\_knights,
    att\_white\_queens\_black\_knights,
    att\_white\_kings\_black\_knights,

    /\* 31-37: MVV = Pawn Captures \& En Passant \*/
    att\_white\_pawns\_black\_pawns,      /\* Pawn trade \*/
    att\_white\_passing,                /\* En Passant Capture \*/
    att\_white\_knights\_black\_pawns,
    att\_white\_bishops\_black\_pawns,
    att\_white\_rooks\_black\_pawns,
    att\_white\_queens\_black\_pawns,
    att\_white\_kings\_black\_pawns,

    /\* 38-39: Castling Rights \*/
    mov\_white\_short\_castle,
    mov\_white\_long\_castle,

    /\* 40: Deferred Negative-SEE Tactical Moves \*/
    promote\_white\_pawns\_sacrifice,

    /\* STAGE 3: STRATEGIC \& QUIET MOVES (Indices 41..62) \*/

    /\* 41-43: Quiet Pawns (Safe -> Neutral -> Open) \*/
    mov\_white\_pawns\_safe,
    mov\_white\_pawns\_neutral,
    mov\_white\_pawns\_open,

    /\* 44-46: Quiet Knights (Safe -> Neutral -> Open) \*/
    mov\_white\_knights\_safe,
    mov\_white\_knights\_neutral,
    mov\_white\_knights\_open,

    /\* 47-49: Quiet Bishops (Safe -> Neutral -> Open) \*/
    mov\_white\_bishops\_safe,
    mov\_white\_bishops\_neutral,
    mov\_white\_bishops\_open,

    /\* 50-52: Quiet Rooks (Safe -> Neutral -> Open) \*/
    mov\_white\_rooks\_safe,
    mov\_white\_rooks\_neutral,
    mov\_white\_rooks\_open,

    /\* 53-55: Quiet Queens (Safe -> Neutral -> Open) \*/
    mov\_white\_queens\_safe,
    mov\_white\_queens\_neutral,
    mov\_white\_queens\_open,

    /\* 56-57: Quiet Kings (Safe -> Neutral) \*/
    mov\_white\_kings\_safe,
    mov\_white\_kings\_neutral,

    /\* 58-62: Quiet Sacrifices \*/
    mov\_white\_pawns\_sacrifice,
    mov\_white\_knights\_sacrifice,
    mov\_white\_bishops\_sacrifice,
    mov\_white\_rooks\_sacrifice,
    mov\_white\_queens\_sacrifice
};

/\* ========================================================================= \*/
/\* BLACK MOVE GENERATOR ROUTINES (Indices 0..62)                            \*/
/\* ========================================================================= \*/
gen\_func black\_gen\_routines\[63] = {

    /\* STAGE 2: LOUD \& TACTICAL MOVES (Indices 0..40) \*/

    /\* 0-6: Winning \& Equal Pawn Promotions (Highest Value Forcing Lines) \*/
    promote\_black\_pawns\_white\_queens,
    promote\_black\_pawns\_white\_rooks,
    promote\_black\_pawns\_white\_bishops,
    promote\_black\_pawns\_white\_knights,
    promote\_black\_pawns\_safe,
    promote\_black\_pawns\_neutral,
    promote\_black\_pawns\_open,

    /\* 7-12: MVV = Queen Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att\_black\_pawns\_white\_queens,
    att\_black\_knights\_white\_queens,
    att\_black\_bishops\_white\_queens,
    att\_black\_rooks\_white\_queens,
    att\_black\_queens\_white\_queens,    /\* Queen trade \*/
    att\_black\_kings\_white\_queens,

    /\* 13-18: MVV = Rook Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att\_black\_pawns\_white\_rooks,
    att\_black\_knights\_white\_rooks,
    att\_black\_bishops\_white\_rooks,
    att\_black\_rooks\_white\_rooks,      /\* Rook trade \*/
    att\_black\_queens\_white\_rooks,
    att\_black\_kings\_white\_rooks,

    /\* 19-24: MVV = Bishop Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att\_black\_pawns\_white\_bishops,
    att\_black\_knights\_white\_bishops,
    att\_black\_bishops\_white\_bishops,  /\* Bishop trade \*/
    att\_black\_rooks\_white\_bishops,
    att\_black\_queens\_white\_bishops,
    att\_black\_kings\_white\_bishops,

    /\* 25-30: MVV = Knight Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) \*/
    att\_black\_pawns\_white\_knights,
    att\_black\_knights\_white\_knights,  /\* Knight trade \*/
    att\_black\_bishops\_white\_knights,
    att\_black\_rooks\_white\_knights,
    att\_black\_queens\_white\_knights,
    att\_black\_kings\_white\_knights,

    /\* 31-37: MVV = Pawn Captures \& En Passant \*/
    att\_black\_pawns\_white\_pawns,      /\* Pawn trade \*/
    att\_black\_passing,                /\* En Passant Capture \*/
    att\_black\_knights\_white\_pawns,
    att\_black\_bishops\_white\_pawns,
    att\_black\_rooks\_white\_pawns,
    att\_black\_queens\_white\_pawns,
    att\_black\_kings\_white\_pawns,

    /\* 38-39: Castling Rights \*/
    mov\_black\_short\_castle,
    mov\_black\_long\_castle,

    /\* 40: Deferred Negative-SEE Tactical Moves \*/
    promote\_black\_pawns\_sacrifice,

    /\* STAGE 3: STRATEGIC \& QUIET MOVES (Indices 41..62) \*/

    /\* 41-43: Quiet Pawns (Safe -> Neutral -> Open) \*/
    mov\_black\_pawns\_safe,
    mov\_black\_pawns\_neutral,
    mov\_black\_pawns\_open,

    /\* 44-46: Quiet Knights (Safe -> Neutral -> Open) \*/
    mov\_black\_knights\_safe,
    mov\_black\_knights\_neutral,
    mov\_black\_knights\_open,

    /\* 47-49: Quiet Bishops (Safe -> Neutral -> Open) \*/
    mov\_black\_bishops\_safe,
    mov\_black\_bishops\_neutral,
    mov\_black\_bishops\_open,

    /\* 50-52: Quiet Rooks (Safe -> Neutral -> Open) \*/
    mov\_black\_rooks\_safe,
    mov\_black\_rooks\_neutral,
    mov\_black\_rooks\_open,

    /\* 53-55: Quiet Queens (Safe -> Neutral -> Open) \*/
    mov\_black\_queens\_safe,
    mov\_black\_queens\_neutral,
    mov\_black\_queens\_open,

    /\* 56-57: Quiet Kings (Safe -> Neutral) \*/
    mov\_black\_kings\_safe,
    mov\_black\_kings\_neutral,

    /\* 58-62: Quiet Sacrifices \*/
    mov\_black\_pawns\_sacrifice,
    mov\_black\_knights\_sacrifice,
    mov\_black\_bishops\_sacrifice,
    mov\_black\_rooks\_sacrifice,
    mov\_black\_queens\_sacrifice
};
```

\---

## 6\. Lazy Short-Circuiting Efficiency Under MTD(f)

Under Parallel Split-Staged MTD(f), every search call evaluates a tight zero-window null proposition ($

lpha = \\gamma - 1,eta = \\gamma$).

In a well-ordered search tree, Stage 1 (PV/TT Candidate Zone) produces a fail-high ($\\ge \\gamma$) on \~85–90% of nodes. When Stage 1 fails high, the node returns immediately. **Stages 2, 3, and 4 are never initialized, generated, or executed**, preserving maximum nodes-per-second (NPS) throughput across all 16 AMD Zen 5 worker threads.

