# L2_BITBOARDS.md — Layer 2 Architecture Specification & Interface Contract

> **Target Layer:** Layer 2 (Bitboard Intrinsics, Rotated Line-Slicing Occupancies, Precomputed 2D/1D Attack Maps, Zobrist Hashing Substrate & Chess Board Helpers)  
> **Source Files:** `src/octopssp/bitboards.h`, `src/octopssp/bitboards.c`, `src/include/chess.h`, `src/chess.c`, `src/octopssp/include/zobrist.h`, `src/octopssp/pinrays_tmpl.h`, `src/octopssp/attack_tmpl.h`  
> **Target Architecture:** AMD Zen 5 (`-march=znver5` / `-march=znver4`)  
> **Language Standard:** Plain C11 (`-std=c11`)  
> **Policy Enforcement:** Strict Immutability & Contract-Driven Boundary Enforcement

---

## 1. Executive Overview & Layer 2 Scope

Layer 2 provides the raw mathematical and bitwise operations engine alongside baseline board state manipulation utilities for the **OctoPSSP** search kernel:

$$\text{Layer 7 (UCI)} \longrightarrow \text{Layer 6 (Search)} \longrightarrow \text{Layer 5 (Eval)} \longrightarrow \text{Layer 4 (Moves)} \longrightarrow \text{Layer 3 (TT)} \longrightarrow \mathbf{\text{Layer 2 (Bitboards)}} \longrightarrow \text{Layer 1 (Datatypes)}$$

Layer 2 encapsulates five primary computational primitives:
1. **AMD Zen 5 / AVX-512 Hardware Intrinsic Wrappers (`octopssp_*`)**: Hardware-accelerated bit manipulation routines (`_tzcnt_u64`, `_blsr_u64`, `_mm_popcnt_u64`, `_andn_u64`).
2. **Zero-Arithmetic Rotated Line-Slicing Engine**: $O(1)$ occupancy extraction for ranks, files, A1-H8 diagonals, and A8-H1 anti-diagonals using 64-byte aligned shift, mask, and low-mask arrays (`file_shr`, `a1h8_shr`, `a8h1_shr`, `file_lomask`, `a1h8_lomask`, `a8h1_lomask`).
3. **Branchless Attack Vector Tables (`GET_ROOK_ATTACKS`, `GET_BISHOP_ATTACKS`, `GET_QUEEN_ATTACKS`)**: Precomputed 2D lookup matrices (`rank_attacks`, `file_attacks`, `a1h8_attacks`, `a8h1_attacks`), 1D leaping tables (`knight_attacks`, `king_attacks`), perspective pawn attack vectors, and `ray_between[64][64]` masks.
4. **Perspective-Split Node Pin & Ray Initializers**: Fast pin ray lookup masks (`octopssp_init_pin_rays_white`, `octopssp_init_pin_rays_black`).
5. **Chess Board Helper Kernel (`chess.h` / `chess.c`)**: Baseline board state manipulation routines (`octopus_board_clear`, `octopus_board_set_piece`, `octopus_board_update_attacks`, `octopus_board_update_pins`, `octopus_board_check`, `octopus_chess_parse_fen`, `octopus_get_oriented_piece_and_sq`).

All Layer 2 structures are strictly **64-byte cache-line aligned (`alignas(64)`)** to maximize L1 data cache throughput and eliminate false sharing.

---

## 2. Hardware Intrinsic Wrappers (`octopssp_*` Unified API)

Layer 2 wraps all bare-metal hardware bitwise operations with the strict `octopssp_` prefix. High-performance routines in Layers 3–6 MUST use these unified wrappers rather than invoking raw GCC/Clang builtins directly.

```c
/* 64-Bit Hardware Intrinsic Wrappers (bitboards.h) */

/* Trailing Zero Count (LSB Isolation Index 0..63) */
static inline uint32_t octopssp_tzcnt_u64(bitboard_t b) {
    return (uint32_t)_tzcnt_u64(b);
}

/* Reset Lowest Set Bit (x & (x - 1)) */
static inline bitboard_t octopssp_blsr_u64(bitboard_t b) {
    return _blsr_u64(b);
}

/* Population Count (Set Bits Count 0..64) */
static inline uint32_t octopssp_popcnt_u64(bitboard_t b) {
    return (uint32_t)_mm_popcnt_u64(b);
}

/* Bitwise AND-NOT (~not_mask & target) */
static inline bitboard_t octopssp_andn_u64(bitboard_t not_mask, bitboard_t target) {
    return _andn_u64(not_mask, target);
}
```

### 2.1 Intrinsic Behavioral Contracts & Guarantees
* **`octopssp_tzcnt_u64(b)`**: Behavior when `b == 0ULL` returns 64 (AMD Zen 5 hardware specification). Callers iterating through bitboards using `octopssp_tzcnt_u64` MUST check `b != 0ULL` or clear bits via `octopssp_blsr_u64(b)`.
* **`octopssp_blsr_u64(b)`**: Executed in a single CPU cycle (`BLSR` instruction). Atomically strips the lowest set bit.
* **`octopssp_popcnt_u64(b)`**: Executed via dedicated hardware popcount pipeline.

---

## 3. Zero-Arithmetic Rotated Line-Slicing Engine

OctoPSSP eliminates magic bitboard multiplication and heavy memory lookups by employing **zero-arithmetic rotated line slicing**. Occupancies along files, diagonals, and anti-diagonals are mapped directly into contiguous 8-bit line occupancy indices via precomputed 64-byte aligned shift and mask lookup arrays.

### 3.1 64-Byte Aligned Slicing Shift & Mask Tables

```c
extern alignas(64) const uint8_t file_shr[64];
extern alignas(64) const uint8_t a1h8_shr[64];
extern alignas(64) const uint8_t a1h8_mask[64];
extern alignas(64) const uint8_t a8h1_shr[64];
extern alignas(64) const uint8_t a8h1_mask[64];

extern alignas(64) const bitboard_t file_lomask[64];
extern alignas(64) const bitboard_t a1h8_lomask[64];
extern alignas(64) const bitboard_t a8h1_lomask[64];
```

### 3.2 Rotated Vector Extraction Macros

```c
/* 8-Bit Line Occupancy Extraction Macros */
#define RANK_VECTOR(a, b) (((b)->all_pieces >> ((a) & ~7)) & 0xff)
#define FILE_VECTOR(a, b) (((b)->file_pieces >> file_shr[(a)]) & 0xff)
#define A1H8_VECTOR(a, b) (((b)->a1h8_pieces >> a1h8_shr[(a)]) & a1h8_mask[(a)])
#define A8H1_VECTOR(a, b) (((b)->a8h1_pieces >> a8h1_shr[(a)]) & a8h1_mask[(a)])
```

### 3.3 Rotated Occupancy Invariants & Caller Synchronization Rules
When pieces are moved, captured, or placed on `board_t`, callers (or Layer 4 state routines) **MUST update the three rotated bitboards in lockstep with `all_pieces` using XOR updates**:

$$\text{file\_pieces} \mathrel{\oplus}= \text{file\_lomask}[\text{sq}]$$
$$\text{a1h8\_pieces} \mathrel{\oplus}= \text{a1h8\_lomask}[\text{sq}]$$
$$\text{a8h1\_pieces} \mathrel{\oplus}= \text{a8h1\_lomask}[\text{sq}]$$

If any of `file_pieces`, `a1h8_pieces`, or `a8h1_pieces` is out of sync with `all_pieces`, slider attack queries will fail silently, projecting incorrect attack rays.

---

## 4. Branchless Attack Vector Tables & Ray Lookups

Layer 2 exposes precomputed attack matrices for all piece types.

### 4.1 Precomputed Attack Array Declarations

```c
/* 2D Slider Attack Tables (256 8-Bit Occupancies x 64 Squares) */
extern alignas(64) bitboard_t rank_attacks[256][64];
extern alignas(64) bitboard_t file_attacks[256][64];
extern alignas(64) bitboard_t a1h8_attacks[256][64];
extern alignas(64) bitboard_t a8h1_attacks[256][64];

/* 1D Leaping Piece Attack Tables */
extern alignas(64) bitboard_t knight_attacks[64];
extern alignas(64) bitboard_t king_attacks[64];

/* Perspective 1D Pawn Attack Tables */
extern alignas(64) bitboard_t pawn_attacks_white[64];
extern alignas(64) bitboard_t pawn_attacks_black[64];

/* 2D Ray Between Lookup Matrix */
extern alignas(64) bitboard_t ray_between[64][64];
```

### 4.2 Branchless Slider Attack Functions & Macros

```c
#define GET_ROOK_ATTACKS(f, brd)   (rank_attacks[RANK_VECTOR(f, brd)][f] | file_attacks[FILE_VECTOR(f, brd)][f])
#define GET_BISHOP_ATTACKS(f, brd) (a1h8_attacks[A1H8_VECTOR(f, brd)][f] | a8h1_attacks[A8H1_VECTOR(f, brd)][f])
#define GET_QUEEN_ATTACKS(f, brd)  (GET_ROOK_ATTACKS(f, brd) | GET_BISHOP_ATTACKS(f, brd))

static inline bitboard_t rook_attacks(uint32_t sq, const board_t* brd) {
    return GET_ROOK_ATTACKS(sq, brd);
}

static inline bitboard_t bishop_attacks(uint32_t sq, const board_t* brd) {
    return GET_BISHOP_ATTACKS(sq, brd);
}

static inline bitboard_t queen_attacks(uint32_t sq, const board_t* brd) {
    return GET_QUEEN_ATTACKS(sq, brd);
}
```

### 4.3 Static Ray Between Matrix (`ray_between[sq1][sq2]`)
* If `sq1` and `sq2` lie along a common rank, file, or diagonal, `ray_between[sq1][sq2]` returns a bitboard mask containing all intermediate squares strictly *between* `sq1` and `sq2` (excluding endpoints).
* If `sq1` and `sq2` are not collinear, `ray_between[sq1][sq2]` returns `0ULL`.

---

## 5. Zobrist Hashing Substrate Contract

The Zobrist hashing system provides cryptographic-grade position signature keys for transposition table lookup (Layer 3) and repetition detection (Layer 6).

### 5.1 792 Key Invariant
The Zobrist key pool strictly consists of **792 unique 64-bit random keys**:
* **Pawn keys**: $2 \times 64 = 128$
* **Knight keys**: $2 \times 64 = 128$
* **Bishop keys**: $2 \times 64 = 128$
* **Rook keys**: $2 \times 64 = 128$
* **Queen keys**: $2 \times 64 = 128$
* **King keys**: $2 \times 64 = 128$
* **Castling rights keys**: 16 keys (4-bit bitmask `0..15`)
* **En-passant file keys**: 8 keys (files A..H)

**Side-to-Move Key Exemption**: Due to OctoPSSP's **perspective split architecture**, separate side-to-move Zobrist keys are eliminated. `TT_White` and `TT_Black` (Layer 3) are physically segregated pools, so side-to-move is implicitly encoded by selecting the color-segregated table.

---

## 6. Initialization & State Setup API (`octopssp_init_bitboards`)

```c
/* Master Bitboard Initializer (Called once at engine boot) */
void octopssp_init_bitboards(void);

/* Perspective-Split Pin & Ray Initializers */
void octopssp_init_pin_rays_white(board_t* brd);
void octopssp_init_pin_rays_black(board_t* brd);
```

### 6.1 Boot Sequence Contract
Higher layers (Layer 7 UCI driver or test runners) MUST invoke `octopssp_init_bitboards()` exactly once before executing any move generation, evaluation, or search routines. Calling any Layer 2 attack lookup macro prior to `octopssp_init_bitboards()` will read uninitialized zero-memory.

---

## 7. Layer 2 C11 Board Helper API (`chess.h` / `chess.c`)

`chess.h` and `chess.c` provide baseline board state manipulation and verification functions. Because these helper functions directly consume Layer 2 rotated bitboard vectors (`file_pieces`, `a1h8_pieces`, `a8h1_pieces`), attack tables (`rank_attacks`, `file_attacks`, etc.), and pin ray masks, they are formally categorized under **Layer 2**.

```c
/* Resets board_t struct to a completely empty state */
void octopus_board_clear(board_t* brd);

/* Places or removes a piece on a square, updating piece bitboards,
 * occupancies, rotated line slices, attacks, and pins in lockstep */
void octopus_board_set_piece(board_t* brd, square_t sq, piece_type_t piece, color_t color);

/* Recalculates per-piece-type and aggregated attack bitboards for a side */
void octopus_board_update_attacks(board_t* brd, color_t side);

/* Recalculates pinned pieces and king-to-pinner ray masks for a side */
void octopus_board_update_pins(board_t* brd, color_t side);

/* Performs exhaustive structural consistency validation across all bitboards,
 * occupancies, attacks, pins, and king counts.
 * Returns true if board_t is 100% internally consistent, false otherwise. */
bool octopus_board_check(const board_t* brd);

/* Parses a pure piece-placement FEN string into board_t.
 * Resets the board, populates piece bitboards and occupancies, and verifies king presence.
 * Returns true if both white and black kings are present, false otherwise. */
bool octopus_chess_parse_fen(const char* fen_str, board_t* brd);

/* Extracts piece type (1..6 for friendly, 7..12 for enemy relative to perspective)
 * and oriented square (flipped vertically for black perspective). */
uint8_t octopus_get_oriented_piece_and_sq(const board_t* brd, square_t sq, color_t perspective, square_t* out_sq);
```

### 7.1 `octopus_board_check` State Audit Gate

Under `-DVERIFY_STATE` builds, `octopus_board_check` validates every structural invariant of `board_t`. Higher layers can assert `octopus_board_check(brd) == true` to verify that state modification routines maintain dual-perspective consistency.

---

## 8. Caller Pre-Conditions & Layer Boundary Enforcement

1. **Rotated Bitboard Integrity**: Callers executing manual bitboard edits (such as FEN setup in `chess.c` or move application in Layer 4) MUST maintain exact synchrony between `all_pieces` and the three rotated line-slicing bitboards (`file_pieces`, `a1h8_pieces`, `a8h1_pieces`).
2. **Intrinsic Width Safety**: Square parameters passed to attack macros (`GET_ROOK_ATTACKS(sq, brd)`, `knight_attacks[sq]`) MUST be strictly within $0 \dots 63$.
3. **Layer Freezing**: Layer 2 implementation files (`bitboards.c`, `bitboards.h`, `chess.c`, `chess.h`) are **FROZEN** once unit tests (`test_bitboards.c`, `test_chess.c`) pass 100%. Higher layers MUST NOT retro-fit additional lookup tables or logic into Layer 2 without an approved **Architectural Reassessment Proposal**.
