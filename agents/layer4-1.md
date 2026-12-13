# Layer 4 - Phase 1: MovePicker & Micro-Generators Specification (layer4-1.md)
# Target Engine: Octopus Chess Engine / OctoPSSP Kernel
# Standard: C11 (-std=c11) | Architecture: AMD Zen 5 (znver5)

## 1. Executive Summary & Deliverables

Phase 1 of Layer 4 defines the MovePicker state machine, move-packing bitfield domain, and atomic sub-generators.

### Key Output Files
- `src/octopssp/include/movegens.h`: Move packing macros, `move_picker_t` struct, and `prep_moves` declarations.
- `src/octopssp/movegens_impl.h`: Macro specialization template for color paths (`PLAYER` / `OPPONENT`).
- `src/octopssp/movegens.c`: Dual-color inclusion of `movegens_impl.h` housing `move_picker_next_white` and `move_picker_next_black`.

---

## 2. Technical Invariants & Rules

### Rule 1: Move Packing Domain Macros
Move packing operates on stateless 16-bit unsigned scalars (`uint16_t`). Do NOT couple move packing with `board_t` or `state_info_t`.

```c
#define PACK_MOVE(from, to, flags) \
    ((uint16_t)(((uint16_t)(to) & 0x3F) | (((uint16_t)(from) & 0x3F) << 6) | (((uint16_t)(flags) & 0x0F) << 12)))

#define UNPACK_MOVE_TO(m)    ((uint8_t)((m) & 0x3F))
#define UNPACK_MOVE_FROM(m)  ((uint8_t)(((m) >> 6) & 0x3F))
#define UNPACK_MOVE_FLAGS(m) ((uint8_t)(((m) >> 12) & 0x0F))

#define MOVE_NONE 0x0000U
```

### Rule 2: MovePicker State Frame (`move_picker_t`)
`move_picker_t` is instantiated per search stack frame:

```c
typedef struct {
    uint64_t generator_bitfield;  /* Active sub-generator indices (Bits 0..62) */
    bitboard froms;               /* Active origin pieces bitboard cursor */
    bitboard tos;                 /* Active destination target squares bitboard cursor */
    uint32_t current_from_sq;     /* Active source square being processed */
    uint8_t  stage;               /* Active MovePicker stage (1..4) */
    uint16_t tt_move;             /* Hash move searched in Stage 1 to deduplicate */
} move_picker_t;
```

### Rule 3: Inline Stage Initialization (`prep_moves`)
`prep_moves` must be marked `static inline` in `movegens.h` to minimize call overhead.

```c
static inline void PLAYER(prep_moves_stage2)(move_picker_t* picker, const board_t* brd, uint16_t tt_move) {
    picker->stage = 2;
    picker->froms = 0ULL;
    picker->tos = 0ULL;
    picker->current_from_sq = SQ_NONE;
    picker->tt_move = tt_move;
    picker->generator_bitfield = STAGE2_TACTICAL_MASK & (~brd->generator_bitfield);
}
```

### Rule 4: Sub-Generator Dispatcher (`next_move`)
- Use `_tzcnt_u64(picker->generator_bitfield)` for O(1) LSB sub-generator index selection.
- Clear bits using `_blsr_u64()`.
- Use GNU C Labeled Computed GOTOs (`goto *gen_labels[gen_index]`).
- Prefix every sub-generator label with `__asm__ volatile (".p2align 6");` for 64-byte L1i alignment.
- **CRITICAL**: Check `if (picker->froms == 0ULL)` before loading origin piece bitboards to prevent cursor resets during multi-piece generator passes when target bitboards (`picker->tos`) exhaust.

---

## 3. Sub-Generator Ordering Matrix (Indices 0..62)

1. **Indices 0..6**: Winning / Equal Pawn Promotions (Queen, Rook, Bishop, Knight).
2. **Indices 7..37**: MVV-LVA Captures & En Passant (Queen, Rook, Bishop, Knight, Pawn targets).
3. **Indices 38..39**: Castling (Short & Long).
4. **Index 40**: Deferred Negative-SEE Sacrifices.
5. **Indices 41..57**: Quiet Piece Steps (Pawns, Knights, Bishops, Rooks, Queens, Kings).
6. **Indices 58..62**: Quiet Sacrifices.

---

## 4. Instructions for Qwen 32B Code Generator

1. **No Code Truncation**: Output all 63 sub-generator labels in full. Do NOT emit stubs like `/* remaining 60 generators */`.
2. **Standard Compliance**: Use C11 (`-std=c11`) with GNU extensions for computed GOTOs.
3. **Double-Check Invariants**: Verify that `prep_moves` is `static inline` and `move_picker_next` lives in `movegens.c`.

