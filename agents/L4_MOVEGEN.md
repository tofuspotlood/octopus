# L4_MOVEGEN.md — Layer 4 Architecture Specification & Interface Contract

> **Target Layer:** Layer 4 (Move Generation, MovePicker Sub-Generator Matrix, LSB Dispatch & Pure State Transition Machine)  
> **Source Files:** `src/octopssp/moves.h`, `src/octopssp/moves.c`, `src/octopssp/movegens.h`, `src/octopssp/movegens.c`, `src/octopssp/templates/makemove_tmpl.h`, `src/octopssp/templates/unmakemove_tmpl.h`, `src/octopssp/templates/movegens_part1_dispatch_tmpl.h`, `src/octopssp/templates/movegens_part2_promos_heavy_captures_tmpl.h`, `src/octopssp/templates/movegens_part3_light_captures_castle_tmpl.h`, `src/octopssp/templates/movegens_part4_quiets_tmpl.h`  
> **Target Architecture:** AMD Zen 5 (`-march=znver5` / `-march=znver4`)  
> **Language Standard:** Plain C11 (`-std=c11`)  
> **Policy Enforcement:** Strict Immutability & Contract-Driven Boundary Enforcement

---

## 1. Executive Overview & Layer 4 Scope

Layer 4 constitutes the raw computational engine (the F1 engine) of the **OctoPSSP** search kernel:

$$	ext{Layer 7 (UCI)} \longrightarrow 	ext{Layer 6 (Search)} \longrightarrow 	ext{Layer 5 (Eval)} \longrightarrow \mathbf{	ext{Layer 4 (Moves)}} \longrightarrow 	ext{Layer 3 (TT)} \longrightarrow 	ext{Layer 2 (Bitboards)} \longrightarrow 	ext{Layer 1 (Datatypes)}$$

Layer 4 encapsulates two primary execution engines:
1. **MovePicker Sub-Generator Matrix & LSB Dispatch Engine**: A monolithic C11 driver operating via 64-bit hardware LSB trailing-zero count dispatch (`_tzcnt_u64(generator_bitfield)`) and computed GOTOs (`__asm__ volatile (".p2align 6")`), emitting candidate moves strictly on demand across 4 staged phases.
2. **Pure State Transition Machine (`octopssp_make_move` / `octopssp_unmake_move`)**: Executes bitboard updates, rotated line-slicing map synchronization, Zobrist updates, castling mask changes, and NNUE `dirty_log_t` entries with **zero critical-path bounds checks or legality validation logic**.

Layer 4 depends exclusively upon Layer 1 (`types.h`, `state_info.h`, `macro_utils.h`), Layer 2 (`bitboards.h`), and Layer 3 (`tt.h`, `qtt.h`). Upward includes to Layer 5 (`eval.h`) or Layer 6 (`search.h`) are **STRICTLY PROHIBITED**.

---

## 2. MovePicker Sub-Generator Classification Matrix (Indices 0..63)

Move generation in OctoPSSP is decomposed into 64 atomic sub-generators organized across 4 sequential search stages. Each sub-generator operates on a specific piece category, target subset, and move classification.

```
       Stage 1: Candidate Seeding (TT / QTT Move & Killer Moves)
                                │
                                ▼
       Stage 2: Tactical Sub-Generators (Indices 0..37)
       ├── Promotions (Queen, Rook, Bishop, Knight)         [0..3]
       ├── Heavy MVV-LVA Captures (vs. Queen, Rook, Bishop) [4..21]
       ├── Light MVV-LVA Captures (vs. Knight, Pawn)        [22..28]
       ├── En Passant Capture                              [29]
       ├── Castling (Short & Long)                         [35..36]
       └── Promotion Sacrifice                             [37]
                                │
                                ▼
       Stage 3: Quiet Sub-Generators (Indices 38..63)
       ├── Safe Quiet Moves       (Defended=1, Threatened=0) [38..44]
       ├── Neutral Quiet Moves    (Defended=0, Threatened=0) [45..51]
       ├── Contested Quiet Moves  (Defended=1, Threatened=1) [52..57]
       └── Hostile Quiet Moves    (Defended=0, Threatened=1) [58..63]
                                │
                                ▼
       Stage 4: Quiescence Leaf Evaluation (Fallback / Rest Stage)
```

### 2.1 Complete Sub-Generator Index Mapping Table

| Index Range | Generator Category | Target Filter / Piece Type | Flag Encoded |
| :--- | :--- | :--- | :--- |
| **0..3** | Pawn Promotions | Queen (0), Rook (1), Bishop (2), Knight (3) | `FLAG_PROMOTION_*` |
| **4..9** | MVV-LVA Captures vs Queen | Pawn, Knight, Bishop, Rook, Queen, King | `FLAG_NORMAL` |
| **10..15** | MVV-LVA Captures vs Rook | Pawn, Knight, Bishop, Rook, Queen, King | `FLAG_NORMAL` |
| **16..21** | MVV-LVA Captures vs Bishop | Pawn, Knight, Bishop, Rook, Queen, King | `FLAG_NORMAL` |
| **22..27** | MVV-LVA Captures vs Knight | Pawn, Knight, Bishop, Rook, Queen, King | `FLAG_NORMAL` |
| **28** | MVV-LVA Captures vs Pawn | Pawn vs Pawn Captures | `FLAG_NORMAL` |
| **29** | En Passant Capture | Pawn En Passant Target Square | `FLAG_EN_PASSANT` |
| **30..34** | Remaining Light Captures | Piece Captures vs Pawns | `FLAG_NORMAL` |
| **35..36** | Castling Moves | Short Castle (35), Long Castle (36) | `FLAG_CASTLE_SHORT / LONG` |
| **37** | Promotion Sacrifice | Underpromotions in Tactical Context | `FLAG_PROMOTION_*` |
| **38..44** | Safe Quiet Moves | Pawn Single, Pawn Double, Knight, Bishop, Rook, Queen, King | `FLAG_NORMAL` |
| **45..51** | Neutral Quiet Moves | Pawn Single, Pawn Double, Knight, Bishop, Rook, Queen, King | `FLAG_NORMAL` |
| **52..57** | Contested Quiet Moves | Pawn Single, Pawn Double, Knight, Bishop, Rook, Queen | `FLAG_NORMAL` |
| **58..63** | Hostile Quiet Moves | Pawn Single, Pawn Double, Knight, Bishop, Rook, Queen | `FLAG_NORMAL` |

---

## 3. Pawn Generator Mask Contract & Refactor Audit

Pawn move generation is the most subtle component of Layer 4 due to the interaction between non-promotional pushes/captures, promotional pushes/captures, and double-square pushes.

### 3.1 Non-Promotional Pawn Mask Contract (`~PLAYER_PROMOTION_RANK`)

All non-promotional pawn generators—including quiet single pushes, quiet double pushes, and non-promotional MVV-LVA captures—**MUST explicitly mask origin pawns with `& ~PLAYER_PROMOTION_RANK`**:

```c
/* Correct Origin Masking for Non-Promotional Pawn Generators */
picker->froms = brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK;
```

#### Refactor Defect Audit Warning
During the refactor to dedicated double pawn-push generators, a critical masking discrepancy was identified:
* **Promotional Generators (Indices 0..3)** correctly extract origin pawns via `brd->PLAYER(pawns) & PLAYER_PROMOTION_RANK`. They emit `FLAG_PROMOTION_*` flags for **both** promotional pushes and promotional captures (`push | captures`).
* **Heavy Capture Generators (Indices 4..21)** (specifically `label_att_pawns_queens`, `label_att_pawns_rooks`, and `label_att_pawns_bishops`) were missing the `& ~PLAYER_PROMOTION_RANK` mask.
* **Impact of Missing Mask:** If a Rank 7 pawn captures a Queen on Rank 8, an unmasked `label_att_pawns_queens` generator extracts the Rank 7 pawn and emits a `FLAG_NORMAL` capture (lacking the promotion flag). Passing an unpromoted pawn on Rank 8 to `make_move` causes a severe state desynchronization in perft testing (`test_perft.c`).

**Mandatory Rule:** Every non-promotional pawn generator in `movegens_part2_promos_heavy_captures_tmpl.h`, `movegens_part3_light_captures_castle_tmpl.h`, and `movegens_part4_quiets_tmpl.h` MUST use `brd->PLAYER(pawns) & ~PLAYER_PROMOTION_RANK`.

### 3.2 Double Pawn-Push Generator Logic (`label_mov_pawns_double_*`)

Double pawn pushes require two-stage vacancy verification to ensure that both the intermediate rank and destination rank are completely unoccupied:

```c
PLAYER(label_mov_pawns_double_safe):
    if (picker->froms == 0ULL) {
        picker->froms = brd->PLAYER(pawns) & PLAYER_PAWN_START_RANK;
        if (picker->froms == 0ULL) continue;
    }
    picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);
    picker->froms = octopssp_blsr_u64(picker->froms);
    picker->current_flags = FLAG_NORMAL;
    {
        bitboard_t from_bb = (1ULL << picker->current_from_sq);
        bitboard_t p1_raw = PAWN_PUSH(from_bb) & ~brd->all_pieces;
        bitboard_t p2_raw = (p1_raw != 0ULL) ? (PAWN_PUSH(p1_raw) & ~brd->all_pieces) : 0ULL;
        picker->tos = octopssp_andn_u64(brd->OPPONENT(all_attacks), p2_raw) & brd->PLAYER(all_attacks);
    }
    continue;
```

#### Invariants for Double Pawn Pushes
1. Origin pawns MUST be filtered with `PLAYER_PAWN_START_RANK` (`Rank 2` for White, `Rank 7` for Black).
2. `p1_raw` verifies that the single push square is unoccupied (`& ~brd->all_pieces`).
3. If `p1_raw == 0ULL`, `p2_raw` is forced to `0ULL` (preventing jumping over blocking pieces).
4. Emits `FLAG_NORMAL`. (The en-passant target square `st->en_passant_sq` is updated dynamically by `make_move`).

---

## 4. Pure State Transition Machine (`octopssp_make_move` & `octopssp_unmake_move`)

`octopssp_make_move` and `octopssp_unmake_move` perform pure bitboard state transitions. They act as the bare-metal state engine of OctoPSSP.

### 4.1 Zero Critical-Path Bounds-Checking Policy

Layer 4 routines operate strictly on the guarantee that callers have validated all parameters prior to entry. `make_move` MUST NOT perform:
* Bounds checks on `from` or `to` square indices.
* Legality checks (pin ray calculations, king attack checks, or king capture handlers).
* Parameter sanity guards.

### 4.2 State Mutation Lifecycle (`octopssp_make_move`)

When executing `octopssp_make_move_white(brd, move, st)`:

$$egin{array}{rll}
	ext{1. Piece Bitboard Updates:} & 	ext{brd->pawns\_white} \mathrel{\oplus}= (1	ext{ULL} \ll 	ext{from}) \mid (1	ext{ULL} \ll 	ext{to}) & 	ext{[XOR Piece Move]} \
	ext{2. Occupancy Updates:} & 	ext{brd->all\_pieces\_white} \mathrel{\oplus}= (1	ext{ULL} \ll 	ext{from}) \mid (1	ext{ULL} \ll 	ext{to}) & 	ext{[XOR Occupancy]} \
	ext{3. Rotated Slicing Updates:} & 	ext{brd->file\_pieces} \mathrel{\oplus}= 	ext{file\_lomask}[	ext{from}] \oplus 	ext{file\_lomask}[	ext{to}] & 	ext{[XOR Line Slices]} \
	ext{4. Zobrist Key Updates:} & 	ext{st->zobrist} \mathrel{\oplus}= 	ext{zobrist\_key}[	ext{piece}][	ext{from}] \oplus 	ext{zobrist\_key}[	ext{piece}][	ext{to}] & 	ext{[XOR Hash]} \
	ext{5. NNUE Change Logging:} & 	ext{st->dirty\_log.piece}[0] = 	ext{piece}, 	ext{st->dirty\_log.from\_sq}[0] = 	ext{from} \dots & 	ext{[Log Tuple]}
\end{array}$$

---

## 5. 64-Bit LSB Dispatch & Computed GOTOs

MovePicker uses hardware LSB trailing-zero count instructions (`_tzcnt_u64`) to inspect `picker->generator_bitfield` and execute branchless computed GOTOs directly to 64-byte cache-line aligned sub-generator labels (`.p2align 6`).

### 5.1 LSB Dispatch Kernel (`movegens_part1_dispatch_tmpl.h`)

```c
__asm__ volatile (".p2align 6");
PLAYER(dispatch_loop):
    if (picker->generator_bitfield == 0ULL) {
        return false; /* Stage exhausted */
    }

    uint32_t gen_idx = octopssp_tzcnt_u64(picker->generator_bitfield);
    goto *PLAYER(generator_jump_table)[gen_idx];
```

### 5.2 Computed GOTO Jump Table Alignment

Jump tables are 64-byte cache-line aligned arrays of code labels:

```c
static const void* const PLAYER(generator_jump_table)[64] = {
    &&PLAYER(label_promote_pawns_queens),
    &&PLAYER(label_promote_pawns_rooks),
    &&PLAYER(label_promote_pawns_bishops),
    &&PLAYER(label_promote_pawns_knights),
    &&PLAYER(label_att_pawns_queens),
    /* ... 64 labels aligned via __asm__ volatile (".p2align 6") ... */
};
```

---

## 6. The 4-Part Template Architecture

Layer 4 move generation is divided across 4 specialized template headers:

```
src/octopssp/templates/
├── movegens_part1_dispatch_tmpl.h           <-- Stage Dispatch & LSB Loop Kernel
├── movegens_part2_promos_heavy_captures_tmpl.h <-- Promotions (0..3) & Heavy Captures (4..21)
├── movegens_part3_light_captures_castle_tmpl.h <-- Light Captures (22..34), EP (29), Castling (35..36), Promo Sac (37)
└── movegens_part4_quiets_tmpl.h             <-- Quiet Single/Double Pushes & Piece Steps (38..63)
```

Each template header is re-included twice inside `movegens.c` (once for `PLAYER_COLOR white` and once for `PLAYER_COLOR black`), cleanly emitting perspective-split specialized routines without code duplication.

---

## 7. Caller Pre-Conditions & Contract Responsibilities

Higher-level caller modules (Layer 6 Search, MovePicker Stage drivers, and `test_perft.c`) MUST satisfy all pre-conditions before calling Layer 4 routines:

1. **Move Parameter Unpacking:** `move_t` values passed to `make_move` MUST contain valid square indices in $0 \dots 63$ (`UNPACK_MOVE_FROM(move) < 64` and `UNPACK_MOVE_TO(move) < 64`).
2. **Zero King Captures:** Callers MUST NEVER pass a move that captures an opposing King (`UNPACK_MOVE_TO(move) != king_sq`).
3. **Stage Initialization:** Callers iterating through MovePicker MUST call stage preparation routines (`octopssp_prep_stage2_movegens`, `octopssp_prep_stage3_movegens`) to populate `picker->generator_bitfield` before invoking move generation loops.

---

## 8. Immutability & Architectural Reassessment Policy

As codified in `AGENTS.md`:
* Layer 4 source files (`moves.c`, `moves.h`, `movegens.c`, `movegens.h`, `makemove_tmpl.h`, `unmakemove_tmpl.h`, `movegens_part*.h`) are **FROZEN**.
* **Static Verification Gate:** Before proposing any modification to Layer 4, the following check MUST return zero matches:
  ```bash
  grep -E "leaves_king_in_check|in_check|checkers|king_attacks|PIECE_TYPE_KING" src/octopssp/templates/makemove_tmpl.h
  ```
* Any structural change to sub-generator indices, jump tables, or state transition macros MUST pass through a formal **Architectural Reassessment Proposal** and be audited against bare-metal C11 alignment (`.p2align 6`), L1i cache capacity (32 KiB), and zero-branching invariants.
