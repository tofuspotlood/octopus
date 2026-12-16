# MovePicker Driver Architectural Blueprint & Defensive Specification (`movegens_blueprint.md`)
**Project:** Octopus Ecosystem / OctoPSSP Search Kernel  
**Standard:** C11 (`-std=c11`) | **Target Architecture:** AMD Zen 5 ("Strix Halo" / `znver5`)  
**Scope:** Specification & Contract Directory for `movegens_tmpl.h` and the 4-Part Partition Split  

---

## 1. Architectural Strategy & Concatenation Framework

To maintain bare-metal C11 execution efficiency--preserving register allocation, L1 instruction cache (L1i) 64-byte alignment (`.p2align 6`), and O(1) LSB computed GOTO jump-table dispatch--the MovePicker implementation is compiled as a single monolithic function frame (`octopssp_get_next_move_white` and `octopssp_get_next_move_black`).

To solve the maintenance dilemma during AI-assisted development, the monolithic template (`movegens_tmpl.h`) is partitioned into four modular sub-templates via C preprocessor `#include` directives:

```
                          +------------------------------------+
                          |    movegens_blueprint.md           |
                          |  - State & Register Contracts      |
                          |  - 0..62 Sub-Generator Directory   |
                          |  - Macro DSL Token Rules (CONCAT)  |
                          |  - Defensive Anti-Pattern Manual   |
                          +------------------------------------+
                                             |
             +-------------------------------+-------------------------------+
             |                               |                               |
             v                               v                               v
  +---------------------+         +---------------------+         +---------------------+
  | movegens_part1_     |         | movegens_part2_     |         | movegens_part3_     | ...
  | dispatch.tmpl.h     |         | promos_heavy.tmpl.h |         | light_castle.tmpl.h |
  | (Dispatch & Loop)   |         | (Indices 0..24)     |         | (Indices 25..40)    |
  +---------------------+         +---------------------+         +---------------------+
             |                               |                               |
             +-------------------------------+-------------------------------+
                                             |
                                             v
                          +------------------------------------+
                          |     movegens_tmpl.h (Master)       |
                          |  #include "part1_dispatch.tmpl.h"  |
                          |  #include "part2_promos_heavy..."  |
                          |  #include "part3_light_castle..."  |
                          |  #include "part4_quiets.tmpl.h"    |
                          +------------------------------------+
                                             |
                                             v
                          +------------------------------------+
                          | movegens.c (Zero-Overhead Driver) |
                          +------------------------------------+
```

---

## 2. In-Scope State & Register Contract

Every sub-generator across all four parts operates within the stack frame of `PLAYER(octopssp_get_next_move)`. The following pointers, bitboards, and state cursors are guaranteed to be in scope:

### State Cursors (`move_picker_t* picker`)
| Member | Type | Operational Function |
| :--- | :--- | :--- |
| `picker->froms` | `bitboard_t` | Origin piece mask being drained for the active sub-generator. |
| `picker->tos` | `bitboard_t` | Target destination square mask being drained via LSB intrinsics. |
| `picker->generator_bitfield` | `uint64_t` | Active sub-generator execution bitfield (Stage 2 or Stage 3 mask). |
| `picker->current_from_sq` | `uint32_t` | Origin square (`SQ_A1`..`SQ_H8`) for active move generation. |
| `picker->current_flags` | `uint8_t` | Move flag payload (`FLAG_NORMAL`, `FLAG_PROMOTION_*`, `FLAG_EN_PASSANT`). |
| `picker->current_gen` | `uint8_t` | Active sub-generator index (`0`..`62`). |
| `picker->tt_move` | `uint16_t` | Transposition table hash move evaluated in Stage 1 to deduplicate. |

### Board Substrate (`const board_t* brd`)
| Member / Macro | Operational Function |
| :--- | :--- |
| `brd->PLAYER(pawns)` | Friendly pawn bitboard (`pawns_white` or `pawns_black`). |
| `brd->PLAYER(knights)` | Friendly knight bitboard. |
| `brd->PLAYER(bishops)` | Friendly bishop bitboard. |
| `brd->PLAYER(rooks)` | Friendly rook bitboard. |
| `brd->PLAYER(queens)` | Friendly queen bitboard. |
| `brd->PLAYER(king)` | Friendly king bitboard. |
| `brd->PLAYER(all_pieces)` | Aggregate friendly piece occupancy bitboard. |
| `brd->OPPONENT(all_pieces)` | Aggregate opponent piece occupancy bitboard. |
| `brd->all_pieces` | Master combined occupancy (`all_pieces_white | all_pieces_black`). |
| `brd->PLAYER(all_attacks)` | Friendly combined attack coverage bitboard. |
| `brd->OPPONENT(all_attacks)` | Opponent combined attack coverage bitboard. |
| `brd->file_pieces` | Rotated vertical file occupancy bitboard. |
| `brd->a1h8_pieces` | Rotated A1-H8 diagonal occupancy bitboard. |
| `brd->a8h1_pieces` | Rotated A8-H1 diagonal occupancy bitboard. |

### State Stack (`state_info_t* st`)
| Member | Type | Operational Function |
| :--- | :--- | :--- |
| `st->en_passant_sq` | `square_t` | En-passant target square (`SQ_A6`..`SQ_H6`, `SQ_A3`..`SQ_H3`, or `SQ_NONE`). **NEVER USE `ep_file`!** |
| `st->checkers` | `bitboard_t` | Bitmask of opponent pieces directly checking friendly King. |
| `st->pinned_pieces` | `bitboard_t` | Bitmask of friendly pieces pinned to the King. |
| `st->pin_ray[sq]` | `bitboard_t` | Ray mask connecting pinned piece `sq` to friendly King and pinner. |

---

## 3. Sub-Generator Jump Directory (Indices 0..62)

The execution flow is governed by the static label array `gen_labels[63]`. The table below defines the index, label name, stage allocation, and target file partition for every sub-generator:

| Index | Sub-Generator Label Name | Stage | Target Partition File |
| :---: | :--- | :---: | :--- |
| **0** | `label_promote_pawns_queens` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **1** | `label_promote_pawns_rooks` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **2** | `label_promote_pawns_bishops` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **3** | `label_promote_pawns_knights` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **4** | `label_promote_pawns_safe` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **5** | `label_promote_pawns_neutral` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **6** | `label_promote_pawns_open` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **7** | `label_att_pawns_queens` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **8** | `label_att_knights_queens` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **9** | `label_att_bishops_queens` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **10** | `label_att_rooks_queens` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **11** | `label_att_queens_queens` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **12** | `label_att_kings_queens` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **13** | `label_att_pawns_rooks` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **14** | `label_att_knights_rooks` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **15** | `label_att_bishops_rooks` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **16** | `label_att_rooks_rooks` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **17** | `label_att_queens_rooks` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **18** | `label_att_kings_rooks` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **19** | `label_att_pawns_bishops` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **20** | `label_att_knights_bishops` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **21** | `label_att_bishops_bishops` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **22** | `label_att_rooks_bishops` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **23** | `label_att_queens_bishops` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **24** | `label_att_kings_bishops` | Stage 2 (Tactical) | `movegens_part2_promos_heavy_captures.tmpl.h` |
| **25** | `label_att_pawns_knights` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **26** | `label_att_knights_knights` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **27** | `label_att_bishops_knights` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **28** | `label_att_rooks_knights` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **29** | `label_att_queens_knights` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **30** | `label_att_kings_knights` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **31** | `label_att_pawns_pawns` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **32** | `label_att_passing` (En Passant) | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **33** | `label_att_knights_pawns` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **34** | `label_att_bishops_pawns` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **35** | `label_att_rooks_pawns` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **36** | `label_att_queens_pawns` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **37** | `label_att_kings_pawns` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **38** | `label_mov_short_castle` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **39** | `label_mov_long_castle` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **40** | `label_promote_pawns_sacrifice` | Stage 2 (Tactical) | `movegens_part3_light_captures_castle.tmpl.h` |
| **41** | `label_mov_pawns_safe` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **42** | `label_mov_knights_safe` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **43** | `label_mov_bishops_safe` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **44** | `label_mov_rooks_safe` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **45** | `label_mov_queens_safe` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **46** | `label_mov_kings_safe` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **47** | `label_mov_pawns_neutral` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **48** | `label_mov_knights_neutral` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **49** | `label_mov_bishops_neutral` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **50** | `label_mov_rooks_neutral` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **51** | `label_mov_queens_neutral` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **52** | `label_mov_kings_neutral` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **53** | `label_mov_pawns_contested` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **54** | `label_mov_knights_contested` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **55** | `label_mov_bishops_contested` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **56** | `label_mov_rooks_contested` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **57** | `label_mov_queens_contested` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **58** | `label_mov_pawns_hostile` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **59** | `label_mov_knights_hostile` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **60** | `label_mov_bishops_hostile` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **61** | `label_mov_rooks_hostile` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |
| **62** | `label_mov_queens_hostile` | Stage 3 (Quiet) | `movegens_part4_quiets.tmpl.h` |

---

## 4. Macro DSL Expansion Contract (`macro_utils.h`)

### Absolute Rule: Zero Preprocessor String Comparisons
In the ISO C preprocessor, `#if` expressions containing undefined or non-numeric identifiers evaluate to `0`. Consequently, `#if PLAYER_COLOR == white` evaluates to `#if 0 == 0` (**TRUE**) during **both** White and Black template expansion passes in `movegens.c`.

**Strict Rule:** Never write `#if PLAYER_COLOR == white` or `#if PLAYER_COLOR == black` in any template header.

### Mandatory Token Concatenation Primitives
All perspective-split operations must be constructed using two-stage token concatenation macros from `macro_utils.h`:

```c
/* Two-stage token concatenation in macro_utils.h */
#define CONCAT_IMPL(a, b) a ## _ ## b
#define CONCAT(a, b) CONCAT_IMPL(a, b)

#define PLAYER(name)   CONCAT(name, PLAYER_COLOR)
#define OPPONENT(name) CONCAT(name, OPPONENT_COLOR)
```

### Directives Directory
* **Directional Pawn Push:** `PAWN_PUSH(bb)` -> `SHIFT_PAWN_PUSH_white(bb)` (`<< 8`) or `SHIFT_PAWN_PUSH_black(bb)` (`>> 8`).
* **Pawn Attack Bitboards:** `PLAYER_PAWN_ATTACKS(pawns)` -> Shift masks for White (`<< 7 | << 9`) or Black (`>> 7 | >> 9`).
* **Promotion Rank Mask:** `PLAYER_PROMOTION_RANK` -> Rank 7 (`0x00FF000000000000ULL`) for White; Rank 2 (`0x000000000000FF00ULL`) for Black.
* **Pawn Start Rank Mask:** `PLAYER_PAWN_START_RANK` -> Rank 2 (`0x000000000000FF00ULL`) for White; Rank 7 (`0x00FF000000000000ULL`) for Black.

---

## 5. Defensive Anti-Pattern Manual & Pitfall Prevention

### Pitfall 1: Quiet Pawn Push Target Masking (`label_mov_pawns_safe`)
* **Symptom:** Double pawn pushes (`b2b4`, `d2d4`, `f2f4`, `h2h4`) generated in Tier 1 (`label_mov_pawns_safe`) **and** Tier 2 (`label_mov_pawns_neutral`), causing Perft Depth 2 to inflate from 400 to 480 nodes.
* **Root Cause:** Combining `p1` (single push) and `p2` (double push) into `targets` *before* masking with friendly defense (`brd->PLAYER(all_attacks)`) allowed `p2` to inherit `p1`'s friendly defense check.
* **Defensive Invariant:** `p1_safe` and `p2_safe` must evaluate friendly defense independently:
  ```c
  bitboard_t p1 = PAWN_PUSH(from_bb) & ~brd->all_pieces;
  bitboard_t p1_safe = octopssp_andn_u64(brd->OPPONENT(all_attacks), p1) & brd->PLAYER(all_attacks);

  bitboard_t p2 = (p1 != 0ULL && (from_bb & PLAYER_PAWN_START_RANK)) ? (PAWN_PUSH(p1) & ~brd->all_pieces) : 0ULL;
  bitboard_t p2_safe = octopssp_andn_u64(brd->OPPONENT(all_attacks), p2) & brd->PLAYER(all_attacks);

  picker->tos = p1_safe | p2_safe;
  ```

### Pitfall 2: Rotated Occupancy State Mutation Invariance (`unmake_move`)
* **Symptom:** Capture unmaking corrupted rotated line occupancies (`file_pieces`, `a1h8_pieces`, `a8h1_pieces`), causing slider attack functions (`bishop_attacks`, `rook_attacks`, `queen_attacks`) to project attack rays through restored pieces.
* **Defensive Invariant:** Rotated occupancy updates during move execution and unmaking MUST follow conditional capture logic:
  * **Quiet Move:** Toggle `from_sq ^ to_sq` (`from_sq`: 1 -> 0, `to_sq`: 0 -> 1).
  * **Standard Capture:** Toggle `from_sq` ONLY (`from_sq`: 1 -> 0; `to_sq` remains occupied).
  * **En Passant:** Toggle `from_sq ^ to_sq ^ cap_sq`.

### Pitfall 3: Struct Field Drift (`st->en_passant_sq`)
* **Symptom:** Compilation error `'state_info_t' has no member named 'ep_file'`.
* **Defensive Invariant:** En-passant passing generator (`label_att_passing`) must strictly access `st->en_passant_sq` (type `square_t`).

### Pitfall 4: ISO C11 `-Wpedantic` Scope Wrapping
* **Symptom:** GNU extension warnings (`ISO C forbids 'goto *expr;'`) during `-std=c11` build.
* **Defensive Invariant:** `movegens_part1_dispatch.tmpl.h` and master `movegens_tmpl.h` must wrap the function frame at global file scope:
  ```c
  #pragma GCC diagnostic push
  #pragma GCC diagnostic ignored "-Wpedantic"
  #pragma GCC diagnostic ignored "-Wunused-label"

  /* Monolithic MovePicker function definition */

  #pragma GCC diagnostic pop
  ```

### Pitfall 5: Stage 1 Hash Move (`tt_move`) Deduplication
* **Symptom:** Transposition table hash move evaluated twice in Stage 1 and Stage 2/3.
* **Defensive Invariant:** The cursor drain loop in Part 1 MUST enforce deduplication:
  ```c
  if (move == picker->tt_move) {
      continue;
  }
  return move;
  ```

---

## 6. Implementation Verification Protocol

Whenever a sub-template partition file is updated, the changes MUST be validated through the three-tier test suite before publishing:

1. **Layer 2 Chess Helpers Unit Suite:**  
   `./bin/test_chess` -> Validates board clear, piece placement, attack bitboards, and structural integrity checks (`octopus_board_check`).
2. **Layer 4 Move Generator Unit Suite:**  
   `./bin/test_movegens` -> Validates Stage 2/3 bitfield masks, TT move deduplication, dual-color picker independence, and startpos Rank 4/5 attack boundaries.
3. **Multi-Depth Perft Benchmark Suite:**  
   `./bin/test_perft` -> Validates exact leaf node counts across standard positions:
   * **Startpos Depth 1:** 20 nodes
   * **Startpos Depth 2:** 400 nodes
   * **Startpos Depth 3:** 8,902 nodes
   * **Startpos Depth 4:** 197,281 nodes
   * **Startpos Depth 5:** 4,865,609 nodes
