# L1_DATATYPES.md — Layer 1 Architecture Specification & Interface Contract

> **Target Layer:** Layer 1 (Datatypes, Core State Stack, Macro DSL & Board Substrate Initialization Helpers)  
> **Source Files:** `src/include/types.h`, `src/octopssp/include/state_info.h`, `src/octopssp/macro_utils.h`, `src/include/chess.h`  
> **Target Architecture:** AMD Zen 5 (`-march=znver5` / `-march=znver4`)  
> **Language Standard:** Plain C11 (`-std=c11`)  
> **Policy Enforcement:** Strict Immutability & Contract-Driven Boundary Enforcement

---

## 1. Executive Overview & Layer 1 Scope

Layer 1 sits at the absolute foundation of the **Octopus Ecosystem / OctoPSSP Search Kernel** compilation hierarchy:

$$\text{Layer 7 (UCI)} \longrightarrow \text{Layer 6 (Search)} \longrightarrow \text{Layer 5 (Eval)} \longrightarrow \text{Layer 4 (Moves)} \longrightarrow \text{Layer 3 (TT)} \longrightarrow \text{Layer 2 (Bitboards)} \longrightarrow \mathbf{\text{Layer 1 (Datatypes)}}$$

Layer 1 establishes the fundamental C11 type definitions, scalar enumerations, board state memory representations (`board_t`), thread-local search stack frames (`state_info_t`), deferred NNUE mutation logs (`dirty_log_t`), token-concatenation preprocessor macro DSL (`macro_utils.h`), and low-level state initialization routines (`chess.h`).

All higher layers (Layers 2 through 7) depend upon Layer 1 types. Layer 1 itself has **zero external dependencies** outside of C11 standard library headers (`stdint.h`, `stdbool.h`, `stddef.h`).

---

## 2. Scalar Types & Fixed-Width Enumeration Contracts

All identifiers strictly follow standard C11 `snake_case` syntax. CamelCase and PascalCase identifiers are prohibited.

### 2.1 Primitive Data Type Aliases

```c
typedef uint64_t bitboard_t;   /* 64-bit unsigned bitboard mask */
typedef uint64_t bitboard;     /* Alias for legacy/template compatibility */
typedef uint8_t  square_t;     /* Square index (0..63) or SQ_NONE (64) */
typedef uint8_t  piece_type_t; /* Piece category identifier (0..6) */
typedef uint8_t  color_t;      /* Perspective color identifier (0..2) */
typedef uint16_t move_t;       /* 16-bit scalar bit-packed move encoding */
typedef uint8_t  bound_type_t; /* Transposition table bound flag (0..3) */
```

### 2.2 Board Square Enumeration (`square_t`)

Squares are indexed from 0 (`SQ_A1`) to 63 (`SQ_H8`) in little-endian rank-file ordering (A1=0, B1=1 ... H8=63). `SQ_NONE = 64` represents an invalid or sentinel square.

```c
enum {
    SQ_A1 = 0,  SQ_B1, SQ_C1, SQ_D1, SQ_E1, SQ_F1, SQ_G1, SQ_H1,
    SQ_A2 = 8,  SQ_B2, SQ_C2, SQ_D2, SQ_E2, SQ_F2, SQ_G2, SQ_H2,
    SQ_A3 = 16, SQ_B3, SQ_C3, SQ_D3, SQ_E3, SQ_F3, SQ_G3, SQ_H3,
    SQ_A4 = 24, SQ_B4, SQ_C4, SQ_D4, SQ_E4, SQ_F4, SQ_G4, SQ_H4,
    SQ_A5 = 32, SQ_B5, SQ_C5, SQ_D5, SQ_E5, SQ_F5, SQ_G5, SQ_H5,
    SQ_A6 = 40, SQ_B6, SQ_C6, SQ_D6, SQ_E6, SQ_F6, SQ_G6, SQ_H6,
    SQ_A7 = 48, SQ_B7, SQ_C7, SQ_D7, SQ_E7, SQ_F7, SQ_G7, SQ_H7,
    SQ_A8 = 56, SQ_B8, SQ_C8, SQ_D8, SQ_E8, SQ_F8, SQ_G8, SQ_H8,
    SQ_NONE = 64
};
```

### 2.3 Color Enumeration (`color_t`)

```c
enum {
    COLOR_WHITE = 0,
    COLOR_BLACK = 1,
    COLOR_NONE  = 2
};
```

**Zero Runtime Branching Invariant:** Code in hot search loops, evaluation, or move generation routines **MUST NOT** perform runtime conditional branching based on `color_t` (e.g., `if (side == COLOR_WHITE)`). All color-dependent routines are expanded at compile time using perspective-split preprocessor macros (`_white` and `_black`).

### 2.4 Piece Type Enumeration (`piece_type_t`)

```c
enum {
    PIECE_TYPE_NONE   = 0,
    PIECE_TYPE_PAWN   = 1,
    PIECE_TYPE_KNIGHT = 2,
    PIECE_TYPE_BISHOP = 3,
    PIECE_TYPE_ROOK   = 4,
    PIECE_TYPE_QUEEN  = 5,
    PIECE_TYPE_KING   = 6
};
```

### 2.5 Transposition Bound Enumeration (`bound_type_t`)

```c
enum {
    BOUND_NONE  = 0, /* Invalid or uninitialized entry */
    BOUND_UPPER = 1, /* Fail-Low  (score <= alpha)       */
    BOUND_LOWER = 2, /* Fail-High (score >= beta)        */
    BOUND_EXACT = 3  /* Exact Score (alpha < score < beta) */
};
```

---

## 3. Dual-Perspective Board State Representation (`board_t`)

The `board_t` structure represents the complete, dual-perspective chess board state substrate. While functions operate from a specific color's perspective via macro DSL expansion, `board_t` **always maintains complete state synchronization for both players simultaneously**.

```c
typedef struct board_s {
    /* 1. Piece Bitboards (White) */
    bitboard pawns_white;
    bitboard knights_white;
    bitboard bishops_white;
    bitboard rooks_white;
    bitboard queens_white;
    bitboard king_white;

    /* 2. Piece Bitboards (Black) */
    bitboard pawns_black;
    bitboard knights_black;
    bitboard bishops_black;
    bitboard rooks_black;
    bitboard queens_black;
    bitboard king_black;

    /* 3. Color & Total Occupancies */
    bitboard all_pieces_white;
    bitboard all_pieces_black;
    bitboard all_pieces;

    /* 4. Rotated Occupancies for Line Slicing */
    bitboard file_pieces;
    bitboard a1h8_pieces;
    bitboard a8h1_pieces;

    /* 5. Per-Piece-Type Attack Bitboards (White) */
    bitboard pawns_attacks_white;
    bitboard knights_attacks_white;
    bitboard bishops_attacks_white;
    bitboard rooks_attacks_white;
    bitboard queens_attacks_white;
    bitboard king_attacks_white;

    /* 6. Per-Piece-Type Attack Bitboards (Black) */
    bitboard pawns_attacks_black;
    bitboard knights_attacks_black;
    bitboard bishops_attacks_black;
    bitboard rooks_attacks_black;
    bitboard queens_attacks_black;
    bitboard king_attacks_black;

    /* 7. Aggregated Threat Bitboards */
    bitboard all_attacks_white;
    bitboard all_attacks_black;

    /* 8. Dynamic Pin & Hash Metadata */
    bitboard pinned_pieces;
    bitboard pin_ray[64];
    bitboard zobrist;

    /* 9. MovePicker Generator State Mask */
    uint64_t generator_bitfield;
} board_t;
```

### 3.1 Non-Negotiable `board_t` Invariants

Every `board_t` instance passed to or mutated by any engine routine MUST adhere strictly to the following 5 structural invariants:

1. **Piece Disjointness:** `(brd->all_pieces_white & brd->all_pieces_black) == 0ULL`.
2. **Master Occupancy Union:** `brd->all_pieces == (brd->all_pieces_white | brd->all_pieces_black)`.
3. **Color Occupancy Integrity:**
   - `brd->all_pieces_white == (brd->pawns_white | brd->knights_white | brd->bishops_white | brd->rooks_white | brd->queens_white | brd->king_white)`.
   - `brd->all_pieces_black == (brd->pawns_black | brd->knights_black | brd->bishops_black | brd->rooks_black | brd->queens_black | brd->king_black)`.
4. **Exactly One King Per Color:** `octopssp_popcount_u64(brd->king_white) == 1` and `octopssp_popcount_u64(brd->king_black) == 1`.
5. **Rotated Line Slicing Parity:** `file_pieces`, `a1h8_pieces`, and `a8h1_pieces` must at all times remain 100% synchronized with `all_pieces`.

---

## 4. Search Stack State Frame & Mutation History (`state_info_t`)

`state_info_t` represents the per-ply history frame allocated on the search stack. It preserves non-invertible board mutations (Zobrist keys, 50-move rule, castling rights, en-passant square) across `make_move` / `unmake_move` cycles without requiring dynamic memory allocation.

```c
#define MAX_DIRTY_PIECES 3

/* Deferred HalfKA NNUE Mutation Log (Logs up to 3 piece tuples per move) */
typedef struct {
    int          dirty_num;                 /* Modified piece count (1, 2, or 3) */
    piece_type_t piece[MAX_DIRTY_PIECES];   /* Piece type & color identifier */
    square_t     from_sq[MAX_DIRTY_PIECES]; /* Source square (or SQ_NONE) */
    square_t     to_sq[MAX_DIRTY_PIECES];   /* Destination square (or SQ_NONE) */
} dirty_log_t;

/* StateInfo Stack Frame (Allocated per ply on search stack) */
struct state_info {
    /* 1. Non-Invertible Rule State & History */
    uint64_t            zobrist;            /* 64-bit Zobrist position hash key */
    uint64_t            pawn_key;           /* 64-bit Zobrist pawn structure hash */
    uint64_t            non_pawn_key;       /* 64-bit Zobrist non-pawn material hash */
    uint16_t            halfmove_clock;     /* 50-move rule counter (plies since pawn/capture) */
    uint16_t            game_ply;           /* Absolute ply count from root position */
    uint16_t            plies_from_null;    /* Plies elapsed since last null move */
    uint8_t             castling_rights;    /* 4-bit bitmask (WK, WQ, BK, BQ) */
    square_t            en_passant_sq;      /* En-passant target square (or SQ_NONE) */
    piece_type_t        captured_piece;     /* Captured piece type (or PIECE_TYPE_NONE) */

    /* 2. Precomputed Pin & Checker Metadata (Calculated at Node Entry) */
    bitboard            checkers;           /* Active checkers bitmask attacking King */
    bitboard            pinned_pieces;      /* Active color pinned piece bitmask */
    bitboard            pin_ray[64];        /* Precomputed king-to-pinner ray masks per square */

    /* 3. Saved Attack Bitboards (Preserves parent attack masks across Make/Unmake) */
    bitboard_t          saved_pawns_attacks_white;
    bitboard_t          saved_knights_attacks_white;
    bitboard_t          saved_bishops_attacks_white;
    bitboard_t          saved_rooks_attacks_white;
    bitboard_t          saved_queens_attacks_white;
    bitboard_t          saved_king_attacks_white;
    bitboard_t          saved_all_attacks_white;

    bitboard_t          saved_pawns_attacks_black;
    bitboard_t          saved_knights_attacks_black;
    bitboard_t          saved_bishops_attacks_black;
    bitboard_t          saved_rooks_attacks_black;
    bitboard_t          saved_queens_attacks_black;
    bitboard_t          saved_king_attacks_black;
    bitboard_t          saved_all_attacks_black;

    /* 4. Deferred HalfKA NNUE Change Log */
    dirty_log_t         dirty_log;          /* Incremental piece mutation log */

    /* 5. History Stack Linkage */
    struct state_info*  previous;           /* Pointer to parent ply state frame */
};
```

### 4.1 Invariants for `state_info_t`

1. **Stack Allocation Guarantee:** `state_info_t` frames MUST be stack-allocated or embedded within fixed search thread state frames. Heap allocation (`malloc`) is prohibited.
2. **Stack Frame Linkage:** In search, `st->previous` must point to the parent ply's `state_info_t` frame (or `NULL` at search root).
3. **Dirty Log Bound:** `dirty_log.dirty_num` MUST be in `0..3`. Normal moves log 1 piece tuple (quiet/push) or 2 piece tuples (capture/promotion). Castling logs 2 piece tuples (King + Rook). En-passant captures log 2 piece tuples. Maximum valid tuple count is 3.

---

## 5. Token-Concatenation Perspective Macro DSL (`macro_utils.h`)

`macro_utils.h` defines the compile-time perspective expansion primitives. Template headers (`makemove_tmpl.h`, `movegens_tmpl.h`, etc.) are re-included with `PLAYER_COLOR` set to `white` or `black`.

### 5.1 Two-Stage Concatenation Primitives

```c
#define CONCAT_IMPL(a, b) a ## _ ## b
#define CONCAT(a, b) CONCAT_IMPL(a, b)

#define PLAYER(name)   CONCAT(name, PLAYER_COLOR)
#define OPPONENT(name) CONCAT(name, OPPONENT_COLOR)
```

### 5.2 Perspective Constants & Shift Primitives

```c
/* Directional pawn bitshift primitives */
#define SHIFT_PAWN_PUSH_white(bb) ((bb) << 8)
#define SHIFT_PAWN_PUSH_black(bb) ((bb) >> 8)
#define PAWN_PUSH(bb) CONCAT(SHIFT_PAWN_PUSH, PLAYER_COLOR)(bb)

/* Directional pawn promotion & start rank masks */
#define PROMOTION_RANK_white 0x00FF000000000000ULL /* Rank 7 origin pawns */
#define PROMOTION_RANK_black 0x000000000000FF00ULL /* Rank 2 origin pawns */
#define PLAYER_PROMOTION_RANK CONCAT(PROMOTION_RANK, PLAYER_COLOR)

#define PAWN_START_RANK_white 0x000000000000FF00ULL /* Rank 2 origin pawns */
#define PAWN_START_RANK_black 0x00FF000000000000ULL /* Rank 7 origin pawns */
#define PLAYER_PAWN_START_RANK CONCAT(PAWN_START_RANK, PLAYER_COLOR)

/* Castling King & Square Constants */
#define KING_SQ_white SQ_E1
#define KING_SQ_black SQ_E8
#define PLAYER_KING_SQ CONCAT(KING_SQ, PLAYER_COLOR)

#define SHORT_CASTLE_SQ_white SQ_G1
#define SHORT_CASTLE_SQ_black SQ_G8
#define PLAYER_SHORT_CASTLE_SQ CONCAT(SHORT_CASTLE_SQ, PLAYER_COLOR)

#define LONG_CASTLE_SQ_white SQ_C1
#define LONG_CASTLE_SQ_black SQ_C8
#define PLAYER_LONG_CASTLE_SQ CONCAT(LONG_CASTLE_SQ, PLAYER_COLOR)
```

---

## 6. Layer 1 C11 Board Helper API (`chess.h`)

`chess.h` provides baseline board manipulation and state verification functions used primarily by setup routines, FEN parsers, unit test suites, and state sanity checks.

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
```

### 6.1 `octopus_board_check` State Audit Gate

Under `-DVERIFY_STATE` builds, `octopus_board_check` validates every structural invariant defined in Section 3.1. Higher layers can assert `octopus_board_check(brd) == true` to verify that state modification routines maintain dual-perspective consistency.

---

## 7. Caller Pre-Conditions & Contract Responsibilities

Any higher layer (Layers 2 through 7) invoking Layer 1 macros or populating Layer 1 datatypes MUST satisfy the following requirements:

1. **Header Inclusion Flatness:** Includes MUST use flat names (`#include "types.h"`, `#include "state_info.h"`), relying on Makefile `-I` build flags.
2. **Proper Frame Linking:** When allocating `state_info_t` on the search stack, callers MUST call `octopssp_state_init(st)` or manually link `st->previous = parent_st`.
3. **Macro Scope Definition:** Before `#include`ing any template header using `macro_utils.h`, callers MUST define `PLAYER_COLOR` (`white` or `black`) and `OPPONENT_COLOR` (`black` or `white`) in local scope.
4. **No Structural Modification:** Higher layers MUST NOT alter struct offsets, field types, or enum values in Layer 1 headers.

---

## 8. Immutability & Architectural Reassessment Policy

As codified in `AGENTS.md`:
* Layer 1 source and header files (`types.h`, `state_info.h`, `macro_utils.h`, `chess.h`, `chess.c`) are **FROZEN**.
* Any proposal to modify Layer 1 datatypes, struct alignments, or macro definitions MUST pass through a formal **Architectural Reassessment Proposal** and be audited against bare-metal C11 alignment (`alignas(64)`), L1i cache locality, and zero-branching macro invariants before approval.
