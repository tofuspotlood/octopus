# 4-Stage MovePicker & LSB Dispatch Matrix: Technical Specification

## 1\. Executive Overview & Monolithic Architecture

In **OctoPSSP**, move generation and selection are executed by a stack-allocated, stateful `move_picker_t` (`MovePicker<C>`) frame instantiated locally per ply on the search stack. To achieve maximum nodes-per-second (NPS) horsepower across all 16 AMD Zen 5 worker threads, the engine avoids flat move array allocations, dynamic heap buffers, and function-pointer call tables.

Instead, candidate micro-generators are dispatched via **Labeled Computed GOTOs (`goto *labels[index]` via `&&labels[index]`)** within monolithic, color-specialized stage drivers (`move_picker_next_white` and `move_picker_next_black`).

\---

## 2\. Labeled GOTO Dispatch Mechanics & Hardware Data Flow

```text
    ┌─────────────────────────────────────────────────────────┐
    │  Active Generator Mask (picker->generator_bitfield)     │
    │  [ 0000 ... 00100000 ]  (Bit 5 Active)                  │
    └────────────────────────────┬────────────────────────────┘
                                 │
                                 ▼  1 CPU Cycle (_tzcnt_u64)
    ┌─────────────────────────────────────────────────────────┐
    │  gen_index = _tzcnt_u64(generator_bitfield) -> Index 5  │
    └────────────────────────────┬────────────────────────────┘
                                 │
                                 ▼  Computed GOTO Jump (goto *white_gen_labels[5])
    ┌─────────────────────────────────────────────────────────┐
    │  label_promote_white_pawns_open:                        │
    │  (Executes atomic routine inside monolithic frame)      │
    └────────────────────────────┬────────────────────────────┘
                                 │
                                 ▼  Atomic Square Selection (_tzcnt_u64 / _blsr_u64)
    ┌─────────────────────────────────────────────────────────┐
    │  Extract move target square from 'tos', advance cursor  │
    │  If 'tos' & 'froms' exhausted -> _blsr_u64(bitfield)    │
    └─────────────────────────────────────────────────────────┘
```

### Dispatch Algorithm Step-by-Step

1. **LSB Bitfield Index Extraction:** The driver inspects `picker->generator_bitfield`. If non-zero, it executes `_tzcnt_u64(picker->generator_bitfield)` to extract the lowest set bit index in 1 CPU cycle.
2. **Computed GOTO Jump:** Uses the integer index to jump directly into the label address array (`goto *white_gen_labels[gen_index]`), transferring control immediately to the corresponding sub-generator label within the monolithic function.
3. **In-Frame Bitboard Processing:** The invoked label populates `froms` and `tos` bitboards directly inside CPU registers. Destination squares are extracted via `_tzcnt_u64(tos)` and cleared via `_blsr_u64(tos)`.
4. **Bitfield Reset:** When `tos` and `froms` are exhausted, the driver clears the active generator's bit from the mask via `_blsr_u64(picker->generator_bitfield)` and loops to the next set bit.

\---

## 3\. Microarchitectural Advantages of Labeled GOTOs

Replacing function pointer call arrays (`GeneratorTable[index](brd, state)`) with labeled computed GOTOs (`goto *labels[index]`) delivers four critical low-level benefits on target AMD Zen 5 hardware:

1. **Elimination of Stack Frame Overhead:** Standard function pointer calls require `call` and `ret` instructions alongside stack frame prologues and epilogues (`push rbp`, `pop rbp`) for every micro-generator invocation. Housing all 63 sub-generators within a single monolithic function frame eliminates this call-stack overhead entirely.
2. **Continuous CPU Register Retention:** Because all sub-generators reside in the same function frame, the compiler's register allocator keeps hot bitboard variables (`froms`, `tos`, and `generator_bitfield`) continuously pinned in CPU registers across label transitions without spilling them to memory.
3. **BTB Branch Predictor Stability:** Indirect function calls whose targets change rapidly across iterations can trigger Branch Target Buffer (BTB) mispredictions. Computed gotos emit direct indirect jumps (`jmp [rax]`) within a single translation unit, mitigating BTB predictor churn.
4. **L1 Instruction Cache (L1i) Locality:** The CPU fetches instruction stream bytes strictly in **64-byte L1i cache lines** (not 4 KiB OS pages). Inactive sub-generators (such as quiet sacrifices at indices 58–62) are never fetched into L1i if they are not jumped to, preserving L1i capacity for hot search loops.
5. **Cache Line Alignment:** Compiler-wide build flags (`-falign-labels=64 -falign-loops=64`) or inline assembly directives (`.p2align 6`) ensure that all sub-generator labels land cleanly on 64-byte boundaries, preventing label entry instructions from straddling separate cache lines.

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
│  - Evaluates primary candidate move under active zero-window           │
│  - If score >= γ -> RETURN IMMEDIATELY! (Lazy Short-Circuit Cutoff)     │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │ (No Cutoff)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│          Stage 2: Tactical Loud Captures & Equal Promotions             │
│  - Micro-generators 0..40 dispatched via MVV-LVA ordering             │
│  - Filtered by Static Exchange Evaluation (see_ge<C>(pos, move, 0))     │
│  - If score >= γ -> RETURN IMMEDIATELY!                                 │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │ (No Cutoff)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│              Stage 3: Strategic & Quiet Piece Moves                     │
│  - Micro-generators 41..62 dispatched (Safe -> Neutral -> Open)        │
│  - Deduplicates moves previously searched in Stage 1                    │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │ (Depth d <= 0)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│              Stage 4: Quiescence & Check Evasions                       │
│  - Stand-pat evaluation + SEE-filtered capture continuations            │
│  - Triggers perspective-split HalfKA NNUE leaf evaluation pipeline      │
└─────────────────────────────────────────────────────────────────────────┘
```

\---

## 5\. Master Sub-Generator Label Jump Table (63 Atomic Routines)

Below is the complete C11 implementation layout for `moves.c`, demonstrating the monolithic driver, the 63-element label address array, and the LSB dispatch loop:

```c
/* src/octopssp/moves.c - Monolithic MovePicker & Labeled GOTO Dispatcher */

#include "moves.h"
#include "bitboards.h"

/* ========================================================================= */
/* WHITE MOVEPICKER DRIVER (Monolithic Function with Labeled GOTOs)          */
/* ========================================================================= */
uint16_t move_picker_next_white(move_picker_t* picker, board_t* brd, state_info_t* st) {

    /* Label Address Table (Exactly 63 Entries for Indices 0..62) */
    static const void* const white_gen_labels[63] = {

        /* STAGE 2: LOUD & TACTICAL MOVES (Indices 0..40) */

        /* 0-6: Winning & Equal Pawn Promotions */
        [0]  = &&label_promote_white_pawns_black_queens,
        [1]  = &&label_promote_white_pawns_black_rooks,
        [2]  = &&label_promote_white_pawns_black_bishops,
        [3]  = &&label_promote_white_pawns_black_knights,
        [4]  = &&label_promote_white_pawns_safe,
        [5]  = &&label_promote_white_pawns_neutral,
        [6]  = &&label_promote_white_pawns_open,

        /* 7-12: MVV = Queen Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) */
        [7]  = &&label_att_white_pawns_black_queens,
        [8]  = &&label_att_white_knights_black_queens,
        [9]  = &&label_att_white_bishops_black_queens,
        [10] = &&label_att_white_rooks_black_queens,
        [11] = &&label_att_white_queens_black_queens,
        [12] = &&label_att_white_kings_black_queens,

        /* 13-18: MVV = Rook Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) */
        [13] = &&label_att_white_pawns_black_rooks,
        [14] = &&label_att_white_knights_black_rooks,
        [15] = &&label_att_white_bishops_black_rooks,
        [16] = &&label_att_white_rooks_black_rooks,
        [17] = &&label_att_white_queens_black_rooks,
        [18] = &&label_att_white_kings_black_rooks,

        /* 19-24: MVV = Bishop Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) */
        [19] = &&label_att_white_pawns_black_bishops,
        [20] = &&label_att_white_knights_black_bishops,
        [21] = &&label_att_white_bishops_black_bishops,
        [22] = &&label_att_white_rooks_black_bishops,
        [23] = &&label_att_white_queens_black_bishops,
        [24] = &&label_att_white_kings_black_bishops,

        /* 25-30: MVV = Knight Captures (LVA: Pawn -> Knight -> Bishop -> Rook -> Queen -> King) */
        [25] = &&label_att_white_pawns_black_knights,
        [26] = &&label_att_white_knights_black_knights,
        [27] = &&label_att_white_bishops_black_knights,
        [28] = &&label_att_white_rooks_black_knights,
        [29] = &&label_att_white_queens_black_knights,
        [30] = &&label_att_white_kings_black_knights,

        /* 31-37: MVV = Pawn Captures & En Passant */
        [31] = &&label_att_white_pawns_black_pawns,
        [32] = &&label_att_white_passing,
        [33] = &&label_att_white_knights_black_pawns,
        [34] = &&label_att_white_bishops_black_pawns,
        [35] = &&label_att_white_rooks_black_pawns,
        [36] = &&label_att_white_queens_black_pawns,
        [37] = &&label_att_white_kings_black_pawns,

        /* 38-39: Castling Rights */
        [38] = &&label_mov_white_short_castle,
        [39] = &&label_mov_white_long_castle,

        /* 40: Deferred Negative-SEE Tactical Moves */
        [40] = &&label_promote_white_pawns_sacrifice,

        /* STAGE 3: STRATEGIC & QUIET MOVES (Indices 41..62) */

        /* 41-43: Quiet Pawns (Safe -> Neutral -> Open) */
        [41] = &&label_mov_white_pawns_safe,
        [42] = &&label_mov_white_pawns_neutral,
        [43] = &&label_mov_white_pawns_open,

        /* 44-46: Quiet Knights (Safe -> Neutral -> Open) */
        [44] = &&label_mov_white_knights_safe,
        [45] = &&label_mov_white_knights_neutral,
        [46] = &&label_mov_white_knights_open,

        /* 47-49: Quiet Bishops (Safe -> Neutral -> Open) */
        [47] = &&label_mov_white_bishops_safe,
        [48] = &&label_mov_white_bishops_neutral,
        [49] = &&label_mov_white_bishops_open,

        /* 50-52: Quiet Rooks (Safe -> Neutral -> Open) */
        [50] = &&label_mov_white_rooks_safe,
        [51] = &&label_mov_white_rooks_neutral,
        [52] = &&label_mov_white_rooks_open,

        /* 53-55: Quiet Queens (Safe -> Neutral -> Open) */
        [53] = &&label_mov_white_queens_safe,
        [54] = &&label_mov_white_queens_neutral,
        [55] = &&label_mov_white_queens_open,

        /* 56-57: Quiet Kings (Safe -> Neutral) */
        [56] = &&label_mov_white_kings_safe,
        [57] = &&label_mov_white_kings_neutral,

        /* 58-62: Quiet Sacrifices */
        [58] = &&label_mov_white_pawns_sacrifice,
        [59] = &&label_mov_white_knights_sacrifice,
        [60] = &&label_mov_white_bishops_sacrifice,
        [61] = &&label_mov_white_rooks_sacrifice,
        [62] = &&label_mov_white_queens_sacrifice
    };

    /* ------------------------------------------------------------------ */
    /* LSB COMPUTED GOTO DISPATCH LOOP                                    */
    /* ------------------------------------------------------------------ */
    while (picker->generator_bitfield != 0ULL) {
        /* Extract lowest set bit index in 1 CPU cycle */
        uint32_t gen_index = _tzcnt_u64(picker->generator_bitfield);

        /* Indirect jump directly to micro-generator label */
        goto *white_gen_labels[gen_index];

        /* ============================================================= */
        /* SUB-GENERATOR LABELS (64-byte Cache-Line Aligned)             */
        /* ============================================================= */

        __asm__ volatile (".p2align 6");
        label_promote_white_pawns_black_queens:
            /* Generate winning pawn promotions capturing queens */
            // ...
            goto next_generator;

        __asm__ volatile (".p2align 6");
        label_promote_white_pawns_black_rooks:
            /* Generate winning pawn promotions capturing rooks */
            // ...
            goto next_generator;

        /* ... [Sub-generator labels 2 through 61] ... */

        __asm__ volatile (".p2align 6");
        label_mov_white_queens_sacrifice:
            /* Generate quiet queen sacrifices */
            // ...
            goto next_generator;

    next_generator:
        /* Reset active generator bit once bitboard target cursors exhaust */
        if (picker->tos == 0ULL && picker->froms == 0ULL) {
            picker->generator_bitfield = _blsr_u64(picker->generator_bitfield);
        }
    }

    return MOVE_NONE;
}
```

\---

## 6\. Lazy Short-Circuiting Efficiency Under MTD(f)

Under Parallel Split-Staged MTD(f), every tree traversal evaluates a tight zero-window proposition ($

lpha = \\gamma - 1,eta = \\gamma$).

In a well-ordered search tree, Stage 1 (PV/TT Candidate Zone) produces a fail-high ($\\ge \\gamma$) on \~85–90% of nodes. When Stage 1 fails high, the node returns immediately. **Stages 2, 3, and 4 are never initialized, generated, or executed**, preserving maximum nodes-per-second (NPS) horsepower across all 16 Zen 5 worker threads.

