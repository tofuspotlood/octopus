# Layer 4 - Phase 2b: Board Mutations & Pin Legality Guards Specification (layer4-2b.md)
# Target Engine: Octopus Chess Engine / OctoPSSP Kernel
# Standard: C11 (-std=c11) | Architecture: AMD Zen 5 (znver5)

## 1. Executive Summary & Deliverables

Phase 2b implements board state mutations (`make_move` / `unmake_move`) and fast 1-cycle pin legality checks.

### Key Output Files
- `src/octopssp/include/moves.h`: Declarations for `make_move`, `unmake_move`, and legality functions.
- `src/octopssp/moves_impl.h`: Macro template for dual-color specialization (`PLAYER` / `OPPONENT`).
- `src/octopssp/moves.c`: Core translation unit compiling White and Black state transition routines.

---

## 2. Technical Invariants & Rules

### Rule 1: State Mutations (`make_move` / `unmake_move`)
- Copy non-invertible state variables (`zobrist`, `castling_rights`, `ep_file`, `halfmove_clock`, `captured_piece`) into `st`.
- Update bitboards in `board_t` using macro DSL (`brd->PLAYER(knights)`, `brd->all_pieces`).
- Update Zobrist hashes incrementally via XOR (`zobrist ^= zobrist.psq[...]`).
- Log piece changes to `st->dirty_log` with **zero SIMD math**.

### Rule 2: Fast Pin Legality Guard (`leaves_king_in_check` / `is_legal`)
- **Fast Path (~90% of moves)**: Check `(from_bb & st->pinned_pieces) == 0`. Unpinned piece moves in non-check positions evaluate to legal in **1 CPU clock cycle**.
- **Pinned Path**: Verify `((1ULL << to_sq) & st->pin_ray[from_sq]) != 0` to ensure pinned pieces step strictly along their pinner ray.
- **En Passant Exception**: Perform rank-occupancy slicing (`all_pieces ^ from_bb ^ ep_captured_sq | to_sq`) to detect unmasked horizontal rook/queen checks.

---

## 3. Instructions for Qwen 32B Code Generator

1. **Dual Color Specialization**: Re-include `moves_impl.h` twice in `moves.c` with `COLOR=WHITE` and `COLOR=BLACK`.
2. **Zero SIMD in State Transitions**: Do NOT calculate NNUE accumulator updates inside `make_move`. Only populate `st->dirty_log`.
3. **Double-Check Invariants**: Ensure en-passant captured piece removal correctly updates both the bitboards and Zobrist keys.

