# Layer 4 - Phase 2a: Search Stack & State History Specification (layer4-2a.md)
# Target Engine: Octopus Chess Engine / OctoPSSP Kernel
# Standard: C11 (-std=c11) | Architecture: AMD Zen 5 (znver5)

## 1. Executive Summary & Deliverables

Phase 2a defines the ply-indexed search stack frame `state_info_t` and deferred NNUE change log `dirty_log_t`.

### Key Output Files
- `src/octopssp/include/state_info.h`: Definitions for `dirty_log_t`, `state_info_t`, and initialization helper functions.

---

## 2. Technical Invariants & Struct Specifications

### Struct 1: Deferred HalfKA NNUE Mutation Log (`dirty_log_t`)
`dirty_log_t` logs up to 3 piece mutations per move with **zero SIMD math**, deferring AVX-512 accumulator updates to leaf nodes (`d <= 0`).

```c
#define MAX_DIRTY_PIECES 3

typedef struct {
    int dirty_num;                             /* Number of modified pieces (1, 2, or 3) */
    uint8_t piece[MAX_DIRTY_PIECES];           /* Piece type & color identifier */
    uint8_t from_sq[MAX_DIRTY_PIECES];         /* Source square (or SQ_NONE) */
    uint8_t to_sq[MAX_DIRTY_PIECES];           /* Destination square (or SQ_NONE) */
} dirty_log_t;
```

### Struct 2: Search Stack State Frame (`state_info_t`)

```c
typedef struct state_info {
    /* 1. Non-Invertible Position Rules & History */
    uint64_t zobrist;                          /* 64-bit Zobrist hash key for position */
    uint64_t pawn_key;                         /* 64-bit Zobrist hash key for pawn structure */
    uint64_t non_pawn_key;                     /* 64-bit Zobrist hash key for non-pawn pieces */
    uint16_t halfmove_clock;                   /* 50-move rule counter (plies since pawn/capture) */
    uint16_t game_ply;                         /* Absolute ply count from game root */
    uint16_t plies_from_null;                  /* Plies elapsed since last null move */
    uint8_t  castling_rights;                  /* 4-bit bitmask (White K/Q, Black K/Q) */
    uint8_t  ep_file;                          /* En-passant target file (0..7, or SQ_NONE) */
    uint8_t  captured_piece;                   /* Captured piece type (or PIECE_NONE) */

    /* 2. Pin & Checker Precomputed Metadata */
    bitboard checkers;                         /* Active checkers bitmask attacking king */
    bitboard pinned_pieces;                    /* Active color pinned piece bitmask */
    bitboard pin_ray;                          /* Precomputed king-to-pinner ray masks */

    /* 3. Deferred HalfKA NNUE Change Log */
    dirty_log_t dirty_log;                     /* Incremental piece mutation log */

    /* 4. History Stack Linkage */
    struct state_info* previous;               /* Linked list pointer to parent ply state */
} state_info_t;
```

### Inline Helper Function
```c
static inline void octopssp_state_init(state_info_t* st) {
    if (!st) return;
    st->zobrist = 0ULL;
    st->pawn_key = 0ULL;
    st->non_pawn_key = 0ULL;
    st->halfmove_clock = 0;
    st->game_ply = 0;
    st->plies_from_null = 0;
    st->castling_rights = 0;
    st->ep_file = SQ_NONE;
    st->captured_piece = PIECE_NONE;
    st->checkers = 0ULL;
    st->pinned_pieces = 0ULL;
    st->pin_ray = 0ULL;
    st->dirty_log.dirty_num = 0;
    st->previous = NULL;
}
```

---

## 3. Key Rules for State Traversal

1. **Draw Detection (`is_draw`)**: Traverses `st->previous` in 2-ply steps (`st->previous->previous`), comparing `zobrist` keys up to `halfmove_clock` or root.
2. **Zero Allocation**: `state_info_t` instances are stack-allocated per ply in `mtd_search`. Zero dynamic heap calls are permitted.

---

## 4. Instructions for Qwen 32B Code Generator

1. **Verify Struct Alignment**: Ensure `state_info_t` fields are ordered by scalar width to minimize structure padding.
2. **Include Pathing**: Use standard C11 `#include` paths relative to `src/octopssp/include/`.

