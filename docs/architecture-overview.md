# Architectural Design Overview: Octopus & OctoPSSP (v4)

> **Target Audience Notice:** This document is the primary technical specification for AI coding agents and human developers building or maintaining the **Octopus** ecosystem and the **OctoPSSP** search kernel. All coding agents MUST adhere strictly to the invariants, conventions, microarchitectural boundaries, and compilation hierarchies detailed herein.

---

## 1. Executive Summary, System Taxonomy & Nomenclature Invariants

To enforce clean systems engineering, modularity, and unambiguous architectural boundaries, the codebase strictly distinguishes between the overarching software ecosystem and the internal search engine kernel:

* **Octopus (The Ecosystem & Executable Target):** Refers to the top-level project identity, repository name, compiled CLI/UCI executable binary (`octopus`), and post-compilation ecosystem suite. This encompasses:
  * Root CLI entry point (`src/octopus.c`) and centralized text catalog (`src/strings.h` / `src/strings.c`).
  * Universal Chess Interface control gateway (`src/uci/uci.h` / `src/uci/uci.c`).
  * Database & Probing Subsystem (`src/books/opening_book.h` / `.c` and `src/books/tablebase.h` / `.c`).
  * Offline PyTorch/ROCm **Quantization-Aware Training (QAT)** pipelines (`nnue_vN.bin`).
  * In-engine **Simultaneous Perturbation Stochastic Approximation (SPSA)** search hyperparameter tuner (`spsa-tune` in `src/training/spsa_tune.h` / `.c`).
  * Multi-threaded self-play trajectory harvester (`selftrain` in `src/training/self_play.h` / `.c`) emitting `.binpack` position archives.
  * Binary opening book prefix-trie serializer (`buildbook` in `src/training/book_builder.h` / `.c` emitting `octo_book.bin`).
  * Integrated unit test harnesses (`src/tests/`) and offline optimization utilities (`src/tools/`).
* **OctoPSSP (The Core Search Engine Kernel):** Refers explicitly to the internal multi-threaded search engine kernel (Layers 1–6 within `src/octopssp/`). The name **OctoPSSP** stands for **Octo (8-way) Parallel Split-Staged Probing**, capturing its core technical mechanics:
  * **Parallel Split-Staged MTD(f)** search driver with variable-window probe narrowing ($N \gg 1$) down to zero-window ($\alpha = \gamma - 1, \beta = \gamma$).
  * **Compile-Time Color Specialization** to eliminate runtime side-to-move branching and protect L1 instruction cache (L1i) locality.
  * O(1) hardware **LSB 63-Label Computed GOTO MovePicker** dispatch matrix driven by single-cycle hardware trailing-zero count intrinsics (`_tzcnt_u64`).
  * Color-partitioned, lockless `TT_White` / `TT_Black` and `QTT_White` / `QTT_Black` transposition memory pools with depth-0 mainline TT spillover.

### Strictly Enforced Nomenclature & Coding Rules:
1. **Deprecated Terminology:** The term `"OctoPuSSP"` is strictly deprecated across all source code, headers, comments, documentation, and agent prompts. Use **OctoPSSP** exclusively for the search kernel.
2. **C Baseline & Formatting:** All kernel code is written in plain **C11** (compiled with `-std=c11`). All identifiers (types, variables, functions, constants, macros, and file names) MUST use strict `snake_case`. CamelCase and PascalCase are forbidden.
3. **Module Namespacing:** Internal search engine headers, exported functions, and data structures within `src/octopssp/` MUST be prefixed with `octopssp_` (e.g., `octopssp_search.h`, `octopssp_search()`).
4. **String Catalog Management:** Plain-text string literals MUST NOT be embedded directly inside core translation units. All user-facing text, CLI help strings, UCI output lines, and diagnostic messages MUST be routed through the centralized message catalog in `src/strings.h` and `src/strings.c` via `msg_id_t` enums.
5. **Repository Footprint:** The codebase is structured into 14 distinct directories containing 56 files across `src/`, `agents/`, `docs/`, `data/`, and root scripts.

---

## 2. Core Architectural Philosophy & Hardware Profile

### Language Baseline & Software Heritage
OctoPSSP evolves from the historical S.M.A.R.T. lineage (co-authored by Menno Knol / *tofus* and Steven Ottenhoff / *steffo* in 1997+) and its multi-threaded successor concept DeepSmart. The kernel is implemented entirely in **plain C11** to eliminate C++ object-oriented abstraction overhead, virtual function table lookups, dynamic allocation churn, and uncontrolled template expansion bloat. Plain C11 guarantees deterministic control over machine instruction layout, CPU register allocation, and L1 instruction cache (L1i) footprint.

### Target Silicon Profile (AMD Zen 5 "Strix Halo")
The engine is specifically engineered for high-performance workstation topology centered on the **AMD AI Max+ 395 ("Strix Halo")** microarchitecture:

* **Compute Topology:** 16 homogeneous Zen 5 physical cores (32 SMT threads), featuring **1 MiB L2 cache per core**, **64 MiB total L3 cache** (32 MiB per 8-core CCX), and **32 KiB 8-way L1 instruction cache (L1i)** per core.
* **Memory Subsystem:** 128 GB LPDDR5X-8000 unified memory delivering 256 GB/s memory bandwidth, eliminating memory bus bottlenecks during concurrent multi-threaded transposition table probing. System memory is allocated using Linux HugePages via `mmap` with `MADV_HUGEPAGE` (or Win32 `VirtualAlloc` with `MEM_LARGE_PAGES` on Windows) to minimize Translation Lookaside Buffer (TLB) misses.
* **SIMD Vector Execution:** Full-width native **AVX-512 and AVX-VNNI SIMD execution**, executing 32 signed 16-bit integer (`int16_t`) vector operations per clock cycle via `_mm512_add_epi16`, `_mm512_sub_epi16`, and `_mm512_dpbusd_epi32`.
* **Offline GPU Acceleration:** Integrated Radeon 8060S graphics (40 RDNA 3.5 Compute Units) sharing unified memory via ROCm/PyTorch for offline Quantization-Aware Training (QAT) of HalfKA NNUE weights.

### Cryptographic Build Audit Protocol (SHA-256 Source Hashing)
To prevent build contamination, desynchronized binary dependencies, and subtle preprocessor defects, the build system enforces an **automated SHA-256 source hashing pass** (`sha256_workflow_protocol.md`). Embedded inside the Makefile's `clean` target and dynamic build pipeline, this process alphabetically scans all source and header files to generate a verifiable cryptographic digest table, providing mathematical source-to-binary traceability.

---

## 3. The 7-Layer Bottom-Up Compilation Hierarchy

To guarantee zero circular header dependencies, maintain modular translation units, and protect strict compilation boundaries, the codebase is organized into seven distinct layers:

```text
┌─────────────────────────────────────────────────────────────────────────┐
│              Layer 7: UCI & Control Gateway (src/uci/uci.c)             │
│    Asynchronous I/O Reader Thread, Command Parser, Stage 0 Book Gateway │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│              Layer 6: Search Kernel (src/octopssp/search.c)             │
│        Parallel Split-Staged MTD(f), Lazy SMP, Zero-Window Search       │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│             Layer 5: Evaluation Pipeline (src/octopssp/eval.c)          │
│        Perspective-Split Lazy NNUE, Finny Tables, StateInfo Diffs       │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│        Layer 4: Move Generation & Driver (src/octopssp/moves.c)         │
│     MovePicker<C>, 63 Sub-Generators, 4-Part Templates & C11 GOTOs      │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│             Layer 3: Segregated TTs (src/octopssp/tt.c / qtt.c)         │
│     TT_White/TT_Black & QTT_White/QTT_Black, Spillover & 16-Byte XOR    │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│  Layer 2: Bitboards, PRNG, Zobrist & Chess Helpers (bitboards.c/chess.c)│
│   Rotated Line Slicing, 792 Zobrist Keys & octopus_board_* Helpers      │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│   Layer 1: Datatypes, History Stack & Macro DSL (types.h/state_info.h)   │
│     Primitive Aliases, state_info_t, dirty_log_t & PLAYER/OPPONENT DSL  │
└─────────────────────────────────────────────────────────────────────────┘
```

---

### Layer 1: DATATYPES, HISTORY STACK & MACRO DSL (`src/include/types.h`, `state_info.h`, `macro_utils.h`)

Layer 1 provides fixed-width primitive bit-packed type aliases, search stack history frames, and perspective token DSL macros.

#### 1. Primitive Bit-Packed Type Aliases (`types.h`):
* `bitboard_t` (or `bitboard`): 64-bit integer representing 8x8 square bitmasks.
* `square_t`: 8-bit unsigned integer (0..63, `SQ_A1`=0 to `SQ_H8`=63, `SQ_NONE`=64).
* `piece_type_t`: 8-bit piece identifier (`PIECE_TYPE_NONE`..`PIECE_TYPE_KING`).
* `color_t`: 8-bit color flag (`COLOR_WHITE`=0, `COLOR_BLACK`=1, `COLOR_NONE`=2).
* `move_t`: 16-bit scalar packed move representation (`PACK_MOVE(from, to, flags)`).
* `bound_type_t`: 8-bit transposition bound tag (`BOUND_NONE`, `BOUND_EXACT`, `BOUND_LOWER`, `BOUND_UPPER`).

#### 2. The `StateInfo` History Stack Layout (`state_info.h`):
Allocated per ply on the search stack to track non-invertible state mutations required for making and unmaking moves:

```c
typedef struct {
    int          dirty_num;                    /* Number of modified pieces (1, 2, or 3) */
    piece_type_t piece[MAX_DIRTY_PIECES];      /* Piece type & color identifier */
    square_t     from_sq[MAX_DIRTY_PIECES];    /* Source square (or SQ_NONE) */
    square_t     to_sq[MAX_DIRTY_PIECES];      /* Destination square (or SQ_NONE) */
} dirty_log_t;

typedef struct state_info {
    /* 1. Game Rules & Non-Invertible History */
    uint64_t zobrist;                          /* 64-bit Zobrist position hash */
    uint64_t pawn_key;                         /* 64-bit Pawn structure Zobrist hash */
    uint64_t non_pawn_key;                     /* 64-bit Non-pawn material Zobrist hash */
    uint16_t halfmove_clock;                   /* 50-move rule counter (plies) */
    uint16_t game_ply;                         /* Absolute ply count from game root */
    uint16_t plies_from_null;                  /* Plies elapsed since last null move */
    uint8_t  castling_rights;                  /* 4-bit castling bitmask (WK, WQ, BK, BQ) */
    uint8_t  ep_file;                          /* En-passant target file (0..7 or SQ_NONE) */
    uint8_t  captured_piece;                   /* Captured piece type (or PIECE_NONE) */

    /* 2. Pin & Checker Precomputed Metadata */
    bitboard checkers;                         /* Active checkers bitmask attacking friendly King */
    bitboard pinned_pieces;                    /* Active color pinned piece bitmask */
    bitboard pin_ray;                          /* Precomputed king-to-pinner ray masks */

    /* 3. Deferred HalfKA NNUE Change Log */
    dirty_log_t dirty_log;                     /* Incremental piece mutation log */

    /* 4. History Stack Linkage */
    struct state_info* previous;               /* Linked list pointer to parent ply state */
} state_info_t;
```

#### 3. Perspective-Split Macro DSL (`macro_utils.h`):
Two-stage preprocessor token concatenation macros enable compile-time color specialization:
```c
#define CONCAT_IMPL(a, b) a ## _ ## b
#define CONCAT(a, b) CONCAT_IMPL(a, b)
#define PLAYER(name)   CONCAT(name, PLAYER_COLOR)
#define OPPONENT(name) CONCAT(name, OPPONENT_COLOR)
```

---

### Layer 2: BITBOARDS, PRNG, ZOBRIST HASHES & CHESS HELPERS (`src/octopssp/include/bitboards.h`, `bitboards.c`, `src/include/prng.h`, `prng.c`, `src/octopssp/include/zobrist.h`, `zobrist.c`, `src/include/chess.h`, `src/chess.c`)

Layer 2 provides 64-bit hardware bit manipulation intrinsics, zero-arithmetic line slicing, 64-bit PRNG engine state, 64-bit Zobrist position hashing, and general chess board state helper functions.

#### 1. Hardware Intrinsics & Rotated Line Slicing (`bitboards.h` / `bitboards.c`):
Extracted 8-bit line occupancy state vectors operate in O(1) time across primary (`all_pieces`) and rotated bitboards (`file_pieces`, `a1h8_pieces`, `a8h1_pieces`):
* **Rank Slicing (`RANK_VECTOR`):** `((b->all_pieces >> (a & ~7)) & 0xff)`
* **File Slicing (`FILE_VECTOR`):** `((b->file_pieces >> file_shr[a]) & 0xff)`
* **Diagonal Slicing (`A1H8_VECTOR` & `A8H1_VECTOR`):**
  * `A1H8_VECTOR(a, b) = ((b->a1h8_pieces >> a1h8_shr[a]) & a1h8_mask[a])`
  * `A8H1_VECTOR(a, b) = ((b->a8h1_pieces >> a8h1_shr[a]) & a8h1_mask[a])`
* **Direct 2D Ray Attack Lookups:** Extracted 8-bit line occupancy vectors index precomputed 64-byte aligned 2D ray attack tables (`rank_attacks`, `file_attacks`, `a1h8_attacks`, `a8h1_attacks`).
* **Pin-Aware Target Masking:** Pinned piece target masks are bitwise ANDed with `ray_between[king_sq][pinner_sq]`, preventing illegal moves by construction.

#### 2. Pseudo-Random Number Generator (PRNG) Subsystem (`src/include/prng.h` & `src/prng.c`):
Provides a fast, high-quality 64-bit pseudo-random number generator baseline (MT19937 algorithm, matching Zobrist key generation, `prng_next64()`, `prng_seed()`) for internal seed generation, Monte Carlo sampling, and offline key hunting tools.

#### 3. 64-Bit Zobrist Position Hashing Subsystem (`src/octopssp/include/zobrist.h` & `src/octopssp/zobrist.c`):
Manages the 792 static Zobrist pseudo-random bitboard keys:
* $12 \times 64 = 768$ piece-square keys (`zobrist_psq[piece][sq]`).
* $16$ castling right keys (`zobrist_castling[rights]`).
* $8$ en-passant file keys (`zobrist_ep[file]`).
*(Note: Due to perspective-split architecture, table selection between `TT_White` and `TT_Black` is implicit, eliminating the need for a side-to-move Zobrist key and reducing the total key count from 793 to 792).*

#### 4. Chess Board Helper Kernel (`src/include/chess.h` & `src/chess.c`):
General chess helper functions managing board state initialization, piece placement, attack map recalculation, pin updates, piece orientation, FEN parsing, and dual-perspective state checking:
* `octopus_board_clear(board_t* brd)`: Resets `board_t` to a completely empty state.
* `octopus_board_set_piece(board_t* brd, square_t sq, piece_type_t piece, color_t color)`: Places or removes a piece on a square, updating piece bitboards, occupancies, rotated line slices, attack maps, and pins in lockstep across both colors.
* `octopus_board_update_attacks(board_t* brd, color_t side)`: Recalculates per-piece-type and aggregated attack bitboards for the specified side.
* `octopus_board_update_pins(board_t* brd, color_t side)`: Recalculates active pinned pieces and king-to-pinner ray masks for the specified side.
* `octopus_board_check(const board_t* brd)`: Performs exhaustive structural consistency validation across all bitboards, occupancies, attacks, pins, and king counts (`board-t-usage-guardrail.md`). Returns `true` if 100% internally consistent, enforcing dual-perspective state integrity invariants.
* `octopus_chess_parse_fen(const char* fen_str, board_t* brd)`: Parses a pure piece-placement FEN string into `board_t`, populating piece bitboards and verifying king presence.
* `octopus_get_oriented_piece_and_sq(const board_t* brd, square_t sq, color_t perspective, square_t* out_sq)`: Extracts piece type and vertically oriented square index relative to active player perspective.

---

### Layer 3: TRANSPOSITION TABLES (`src/octopssp/include/tt.h` / `.c`, `qtt.h` / `.c`, `templates/tt_impl.h`, `templates/qtt_impl.h`)

#### 1. Main Transposition Tables (`TT_White` & `TT_Black`):
Mainline search memory ($d \ge 1$) is physically split into two independent color pools:
* **Working Set Isolation:** `mtd_search_white()` exclusively probes and writes to `TT_White`, while `mtd_search_black()` exclusively accesses `TT_Black`. High-frequency tactical churn on White's plies cannot evict stable positional evaluation bounds or Principal Variation (PV) continuations stored for Black.
* **Zero Side-to-Move Payload Bits:** Table selection is resolved implicitly by the specialized search caller, allowing the side-to-move bit to be omitted entirely from entry payloads and Zobrist hash keys.
* **Lockless 16-Byte XOR Entry Verification:** Entries use 16-byte aligned structures (`tt_entry_t` / `qtt_entry_t`) grouped into 4-entry associative buckets per 64-byte cache line (`tt_bucket_t` / `qtt_bucket_t`). Verification uses XOR encoding: `key_xor_data == zobrist_key ^ payload_64`.
* **Replacement Policy:** Replacement target selection uses an age-decay depth formula:
  $$\text{Replacement Score} = \text{depth} - 6 \times (\text{current\_generation} - \text{entry\_generation})$$

#### 2. Color-Split Quiescent Transposition Tables & Depth-0 Spillover (`QTT_White` & `QTT_Black`):
Allocates dedicated memory pools for Stage 4 quiescence search ($d \le 0$):
* **Absolute PV Protection:** Stage 4 qsearch writes are restricted to `QTT_White` and `QTT_Black`, isolating transient leaf evaluations from `TT_White` and `TT_Black`.
* **Depth-0 Main TT Spillover (`qtt_impl.h`):** Quiescence searches probing QTT leverage `PLAYER(octopssp_qtt_write_with_spillover)` to allow Depth-0 evaluations to spill into Main TT slots when appropriate without polluting deeper search paths.
* **Safe Inter-Table Seeding:** Mainline search ($d \ge 1$) probing `TT_White` or `TT_Black` can safely probe `QTT_White` or `QTT_Black` on a miss **strictly to extract** `tt_move` for MovePicker Stage 1 seeding, completely ignoring the QTT score and depth bounds.

---

### Layer 4: MOVE GENERATION & DRIVER (`src/octopssp/include/movegens.h`, `moves.h`, `movegens.c`, `moves.c`, `templates/*`)

Layer 4 has undergone a **major architectural refactoring and design overhaul** to maximize execution speed, eliminate sorting overhead, and ensure strict L1 instruction cache line discipline.

#### 1. Three-Phase Architectural Partitioning:
1. **Phase 1 (Sub-Generators & Dispatcher):** Atomic move sub-generators and computed GOTO MovePicker dispatcher (`movegens.h`, `movegens_tmpl.h`, `movegens.c`).
2. **Phase 2a (Search Stack & History Frame):** Stack history tracking and state frames (`state_info.h`).
3. **Phase 2b (Board Mutations & Pin Legality):** State transitions (`make_move_PLAYER`, `unmake_move_PLAYER`) and fast pin legality guards (`leaves_king_in_check_PLAYER`) (`moves.h`, `moves.c`).

#### 2. Monolithic 4-Part Template Inclusions (`src/octopssp/templates/`):
To manage compilation size and isolate computed GOTO jump labels cleanly, the MovePicker driver is organized into 4 sub-template inclusion headers:
* `movegens_part1_dispatch_tmpl.h`: Frame entry, state machine initialization, and the 63-label computed GOTO dispatch loop (`goto *gen_labels[gen_index]` via `&&gen_labels[index]`).
* `movegens_part2_promos_heavy_captures_tmpl.h`: Dispatches tactical promotions and heavy MVV-LVA captures (indices 0..37).
* `movegens_part3_light_captures_castle_tmpl.h`: Dispatches light captures, en-passant, and castling rights (indices 38..40).
* `movegens_part4_quiets_tmpl.h`: Dispatches quiet moves across 4 destination square safety Tiers (Safe -> Neutral -> Open -> Sacrifice, indices 41..62).
* `movegens_tmpl.h`: Master inclusion template combining Parts 1 through 4.

#### 3. Hardware O(1) LSB Dispatcher & 63-Label Jump Table:
Move generation coordinates across three data structures within the stack-allocated `MovePicker<C>` frame:
1. `generator_bitfield`: A 64-bit integer mask tracking active move generator categories.
2. `gen_labels`: Precompiled array of 63 computed GOTO labels (`&&gen_label_0` .. `&&gen_label_62`).
3. State Machine Cursors (`froms` & `tos`): Bitboards tracking active source pieces and destination target squares.

```text
┌─────────────────────────────────────────────────────────┐
│  Active Generator Mask (picker->generator_bitfield)     │
│  [ 0000 ... 00100000 ]  (e.g., Bit 5 Active)            │
└────────────────────────────┬────────────────────────────┘
                             │
                             ▼  Hardware Trailing Zero Count (_tzcnt_u64)
┌─────────────────────────────────────────────────────────┐
│  gen_index = _tzcnt_u64(active_mask)  -> Index 5        │
└────────────────────────────┬────────────────────────────┘
                             │
                             ▼  O(1) Computed GOTO Direct Jump
┌─────────────────────────────────────────────────────────┐
│  goto *gen_labels[gen_index];                           │
│  (Jumps directly to 64-byte aligned sub-routine label)  │
└────────────────────────────┬────────────────────────────┘
                             │
                             ▼  Atomic Selection & Reset (_blsr_u64)
┌─────────────────────────────────────────────────────────┐
│  Extract target square from 'tos', advance cursor       │
│  If 'tos' & 'froms' exhausted -> _blsr_u64(active_mask) │
└─────────────────────────────────────────────────────────┘
```

#### 4. Sub-Generator Classification Matrix (Indices 0..62):
Defects in historical engines caused over-generation of pawn moves. OctoPSSP eliminates this by separating single and double pawn pushes into distinct atomic sub-generators:
* **Indices 0..37:** Tactical promotions and MVV-LVA captures (Queen -> Rook -> Bishop -> Knight -> Pawn & En Passant).
* **Indices 38..39:** Short Castling (`O-O`) & Long Castling (`O-O-O`).
* **Index 40:** Deferred negative-SEE tactical sacrifices.
* **Indices 41..57:** Quiet piece pushes (Pawns, Knights, Bishops, Rooks, Queens, Kings) categorized across 4 safety tiers (Safe -> Neutral -> Open). Single vs. double pawn pushes are strictly isolated.
* **Indices 58..62:** Quiet piece sacrifices.

#### 5. Move Packing Domain vs. Board Mutation Domain:
* **Packing Domain (`types.h`):** `PACK_MOVE(from, to, flags)`, `UNPACK_MOVE_FROM`, `UNPACK_MOVE_TO`, `UNPACK_MOVE_FLAGS` execute pure 16-bit scalar bit manipulation.
* **State Transition Domain (`moves.h`):** `PLAYER(make_move)` and `PLAYER(unmake_move)` update `board_t` bitboards, Zobrist keys, halfmove counters, and search stack history frames.
* **Dual-Perspective State Invariant (`board-t-usage-guardrail.md`):** `board_t` represents both sides simultaneously; all move state transitions MUST update friendly pieces, captured enemy pieces, attack bitboards, line slices, and occupancies for both sides synchronously.

#### 6. The 4-Stage Integrated Move Ordering Matrix:
Move ordering is embedded directly into the MovePicker execution pipeline:
* **Stage 1 (PVS Candidate Zone):** Evaluates $d \ge 1$ mainline nodes. Probes hash moves from TT/QTT, Killer slots, and History heuristics.
* **Stage 2 (Tactical Captures & Promotions):** Dispatches atomic capture and promotion generators (indices 0..40) filtered by Static Exchange Evaluation (`see_ge<C>(pos, move, 0)`).
* **Stage 3 (Quiet Pushes & Piece Steps):** Dispatches atomic quiet generators (indices 41..62) across safety tiers, deduplicating moves previously evaluated in Stage 1.
* **Stage 4 (Quiescence & Evasions):** Triggered when $d \le 0$ or `in_check == true`. Generates dedicated check evasions or stand-pat captures filtered by SEE.

---

### Layer 5: EVALUATION PIPELINE (`src/octopssp/include/eval.h` & `src/octopssp/eval.c`)

#### Perspective-Split Lazy HalfKA NNUE Architecture:
Replaces classical hand-crafted evaluation terms with a localized, highly vectorized HalfKA NNUE evaluated strictly at Stage 4 leaf nodes.

#### 1. Topology & Quantized Activation:
* **HalfKA Feature Space:** $768 \times K_{\text{buckets}}$ sparse binary inputs encoding friendly and enemy piece placements relative to the side-to-move's king bucket, utilizing horizontal king-side mirroring to halve feature space.
* **Dual Perspective Accumulators:** Two independent 256-element signed 16-bit integer (`int16_t`) arrays (`accumulator[WHITE]` and `accumulator[BLACK]`).
* **Network Topology:** Concatenates both accumulators $[accumulator[C], accumulator[\sim C]]$ (512 `int16_t` values), feeding a quantized dense architecture:
  $$\text{Input } (768 \times K_{\text{buckets}} \to 256) \times 2 \to \text{Layer 1 } (512 \to 32) \to \text{Layer 2 } (32 \to 1)$$
* **Activation Function:** **Squared Clipped ReLU** ($\text{clamp}(x, 0, 127)^2$), enabling SIMD bit-shift and integer dot-product math.

#### 2. Deferred Accumulator Reconciliation & Inference:
1. **Zero Cycles Paid on Cutoffs:** During search traversal (Stages 1–3), `make_move` performs no SIMD vector additions, merely logging up to 3 modified piece tuples into `StateInfo.dirty_log`. Nodes triggering early beta cutoffs pay **zero SIMD vector cycles**.
2. **Leaf Reconciliation (`refresh_accumulator`):** When `evaluate<C>()` is invoked in Stage 4 ($d \le 0$), it checks if the accumulator is clean:
   * *Same King Bucket:* Walks backward up the `StateInfo` stack to the nearest clean ancestor node and applies incremental SIMD vector updates:
     $$\text{Accumulator}_{\text{new}} = \text{Accumulator}_{\text{old}} + \sum \text{Weights}(\text{added}) - \sum \text{Weights}(\text{removed})$$
   * *King Bucket Changed:* Retrieves the king's bucket entry from `FinnyTable` cache and performs a direct vector refresh.
3. **SIMD Forward Inference Pass:** Activates features via Squared Clipped ReLU and computes quantized dot products through dense layers using AVX-512 `_mm512_dpbusd_epi32` (or AVX2 `_mm256_maddubs_epi16`) in under 25 nanoseconds.
4. **Score Step Quantization:** Raw centipawn outputs are step-quantized (`score & ~0x03`) to dampen evaluation granularity, preventing MTD(f) zero-window search thrashing.

---

### Layer 6: SEARCH ENGINE KERNEL (`src/octopssp/include/search.h` & `src/octopssp/search.c`)

#### Parallel Split-Staged MTD(f) Search Framework:
Driven by **Parallel Split-Staged MTD(f)**, converging on exact minimax scores through repeated zero-window null searches ($\alpha = \gamma - 1, \beta = \gamma$) around a candidate guess $\gamma$.

```text
                     ┌─────────────────────────────────────────┐
                     │          MTD(f) Zero-Window Call        │
                     │       alpha = γ - 1,  beta = γ          │
                     └────────────────────┬────────────────────┘
                                          │
                                          ▼
                     ┌─────────────────────────────────────────┐
                     │          Stage 1: PVS Candidate        │
                     │  Evaluates Primary TT / Killer Move     │
                     └────────────────────┬────────────────────┘
                                          │ (If No Cutoff)
                                          ▼
                     ┌─────────────────────────────────────────┐
                     │       Stage 2: Tactical Captures        │
                     │   Atomic Generation + SEE Filtering     │
                     └────────────────────┬────────────────────┘
                                          │ (If No Cutoff)
                                          ▼
                     ┌─────────────────────────────────────────┐
                     │         Stage 3: Quiet Pushes           │
                     │  Atomic Generation + Deduplication      │
                     └────────────────────┬────────────────────┘
                                          │ (If Depth <= 0)
                                          ▼
                     ┌─────────────────────────────────────────┐
                     │      Stage 4: Quiescence & NNUE         │
                     │    Stand-Pat + Deferred SIMD Leaf Eval  │
                     └─────────────────────────────────────────┘
```

#### Key Execution Mechanics:
* **Root Convergence & Iteration Protection:** The driver loop narrows evaluation bounds until $\text{lowerbound} == \text{upperbound}$. To guarantee wall-clock termination, a hard pass-count ceiling is enforced, falling back to an aspiration window pass if zero-window convergence stalls.
* **Variable-Window Initial Probing & $N \gg 1$ Reduction Mechanics:** To mitigate root iteration thrashing while preserving exact score and PV parity, the MTD(f) driver initially probes a non-zero window $(g - N, g)$, initialized via the SPSA-tunable hyperparameter `mtdf_step_delta`. On subsequent passes, $N$ is halved via bit-shifting ($N \gg 1$) until stepping down to $N = 1$ for regular zero-window search ($\alpha = g - 1, \beta = g$).
  > *Architecture Note & Optimization Status:* The $N \gg 1$ variable-window probe mechanics are incorporated as an initial design suggestion to bound root iterations to $O(\log_2 N)$ and reduce Transposition Table eviction pressure. This approach warrants further empirical analysis and benchmarking during Layer 6 implementation to confirm performance against potential alternative window-decay algorithms in case a superior solution already exists.
* **Stage-1 PVS Integration:** PVS logic is strictly isolated to **Stage 1**. The primary PV move is searched first under the active zero-window, while Stages 2 and 3 execute secondary scout checks.
* **Lazy SMP Parallelism:** Scaled across 16 Zen 5 physical cores (32 SMT threads). Worker threads run with thread-local heuristic tables (Killers, Countermoves, History) and staggered starting depths to prevent cross-core cache line thrashing.
* **Atomic Control Signaling:** Worker threads run lock-free, polling atomic control flags (`stop_flag`, `atomic_gamma`) every 2,048 nodes.
* **Draw Mechanics (`is_draw`):** Evaluates 50-move rule (`halfmove_clock >= 100`) and 2-fold/3-fold repetition along the search path at node entry. Stalemate is evaluated upon MovePicker exhaustion when `in_check == false`.
* **Triangular Array PV Tracking:** Thread-local 2D triangular array `pv_table[MAXDEPTH][MAXDEPTH]` captures principal variations during stack unwinding. Upon completing root iteration D, the PV is stashed in `completed_root_pv`, guaranteeing 100% immunity to TT eviction or mid-search time aborts.

---

### Layer 7 & Probing Subsystem (`src/uci/`, `src/books/`)

#### Probing Subsystem (`src/books/`):
* **Opening Book Reader (`src/books/opening_book.h` / `.c`):** Manages `octo_book.bin` via `mmap` for instant disk lookups with temperature-scaled move selection:
  $$P(\text{move}_i) = \frac{N_i^{1/\tau}}{\sum_j N_j^{1/\tau}}$$
* **Endgame Tablebases (`src/books/tablebase.h` / `.c`):** Manages Syzygy WDL/DTZ endgame tablebase probing, LRU caching, and search integration.

#### UCI Protocol & Stage 0 Gateway (`src/uci/uci.h` / `.c`):
Runs an asynchronous stdin reader thread. Evaluates **Stage 0 skip conditions** inside `uci.c` prior to invoking the search kernel:
* **Skip Conditions:** `own_book == false`, `game_ply > book_depth`, root position `in_check == true`, or explicit search constraints (`searchmoves`, `infinite`, `target_depth`, `nodes`).
* **Gateway Fallthrough:** On a book hit, outputs `bestmove` immediately (~0.01 ms latency); on a miss or skip, falls through cleanly into `octopssp_search()`.

---

## 4. Header Inclusion & One-Way Dependency Matrix

Dependencies flow strictly top-down to eliminate circular references:

```text
src/octopus.c
   ├──> src/strings.h  (Centralized String Catalog & Logging)
   ├──> src/uci/uci.h  (Layer 7: UCI Protocol & Gateway Router)
   │       ├──> src/books/opening_book.h  (Probes octo_book.bin)
   │       └──> src/include/types.h
   ├──> src/books/tablebase.h  (Global Tablebase Initialization)
   ├──> src/training/spsa_tune.h, self_play.h, book_builder.h  (Ecosystem Suite)
   │       └──> src/octopssp/include/search.h  (Invokes engine kernel for batch games)
   └──> src/octopssp/include/search.h  (Layer 6: OctoPSSP Core Kernel)
           ├──> src/books/tablebase.h  (Deep Search Tablebase Probes)
           └──> src/octopssp/include/eval.h  (Layer 5: HalfKA NNUE)
                   └──> src/octopssp/include/moves.h  (Layer 4B: Board Mutations & Legality Guards)
                           ├──> src/octopssp/include/movegens.h  (Layer 4A: 63 Sub-Generators & Dispatcher)
                           │       ├──> src/octopssp/include/qtt.h & tt.h  (Layer 3: Transposition Tables)
                           │       │       └──> src/octopssp/include/bitboards.h  (Layer 2: Bitboards, PRNG, Zobrist & Chess Helpers)
                           │       │               ├──> src/include/prng.h  (Layer 2: 64-Bit PRNG Engine)
                           │       │               ├──> src/octopssp/include/zobrist.h  (Layer 2: 64-Bit Zobrist Keys)
                           │       │               ├──> src/include/chess.h  (Layer 2: Chess Board Helper Kernel)
                           │       │               └──> src/include/types.h  (Layer 1: Primitive Aliases)
                           │       └──> src/include/macro_utils.h  (Layer 1: Macro Token DSL)
                           └──> src/include/state_info.h  (Layer 1: History Stack & DirtyLog)
```

---

## 5. Microarchitectural Discipline & Compile-Time Color Specialization

### File Re-Inclusion Pattern in Plain C11
To eradicate dynamic side-to-move checks without C++ templates, OctoPSSP uses the **C Preprocessor File Re-Inclusion Pattern**:

1. `search_impl.h`: Contains generic search logic using macro specialization (`SPECIALIZE(mtd_search)`).
2. `search.c`: Defines color context macros and includes `search_impl.h` twice:

```c
/* src/octopssp/search.c */
#include "search.h"
#include "macro_utils.h"

/* 1. Compile White Path */
#define COLOR_NAME white
#define OPPOSITE_NAME black
#include "search_impl.h"
#undef COLOR_NAME
#undef OPPOSITE_NAME

/* 2. Compile Black Path */
#define COLOR_NAME black
#define OPPOSITE_NAME white
#include "search_impl.h"
#undef COLOR_NAME
#undef OPPOSITE_NAME
```

### Microarchitectural Effects:
1. **Immediate Operand Binding:** Directional pawn bitshifts (`<< 8` vs `>> 8`), promotion ranks, and castling target squares are emitted directly into machine code as instruction immediates.
2. **Mutually Recursive Call Graphs:** `mtd_search_white()` calls `white_make_move()`, which updates board state metadata and then mutually recurses directly into `mtd_search_black()`.
3. **Callee-Side Register Inversion:** Minimax returns execute callee-side negation (`neg eax`) directly before the return instruction (`ret`), eliminating caller-side register shuffling across color boundaries.
4. **L1 Instruction Cache (L1i) Footprint Discipline:** Duplicating code paths is kept within the 32 KiB L1i capacity per core via selective function inlining, O(1) LSB dispatch, and segregated transposition memory.

---

## 6. AI Coding Agent Guardrail Contract & CI Quality Gates

To prevent AI coding agents from "idiomatically refactoring" hardware optimizations into generic abstraction layers, the codebase enforces a 3-tier contract:

### Tier 1: Repository Specifications & Agent Rulebooks (`AGENTS.md` & `agents/`)
Root contract file (`AGENTS.md`) and layer-specific rulebooks (`agents/layer3.md`, `agents/layer4-1.md` .. `layer4-2c.md`) explicitly forbidding agents from altering:
* Compile-time color specialization.
* Callee-side return sign inversion (`neg eax`).
* O(1) LSB hardware bitfield dispatch (`_tzcnt_u64`).
* Zero-arithmetic line-slicing macros (`RANK_VECTOR`, `FILE_VECTOR`, `A1H8_VECTOR`, `A8H1_VECTOR`).
* Deferred NNUE `DirtyLog` accumulator updates.
* Lockless 16-byte XOR transposition table entries.

### Tier 2: Source-Level `// INVARIANT:` Inline Annotations
Inline comment tags attached directly to micro-optimized code blocks, detailing the exact hardware assembly, register allocation, or L1i cache behavior being protected.

### Tier 3: Automated Verification Gates & Perft Validation in CI
* **`-DVERIFY_STATE` Debug Flag:** State-asserting Perft flag that recalculates 64-bit generator bitfields and Zobrist keys from scratch after every `make_move` / `unmake_move` call to assert exact equality against incremental state.
* **Automated `objdump -d` Disassembly Inspection:** CI script that inspects compiled binaries for hot-loop regressions, checking for 64-byte label alignment (`.p2align 6`), unexpected stack frame allocations, register spills, or dynamic conditional branches (`jcc`).
* **Multi-Depth Perft Leaf Benchmarks (`src/tests/test_perft.c`):**
  * *FEN 1 (Initial Position):* Depth 5 $\to$ 4,865,609 nodes.
  * *FEN 2 (Kiwetech Position):* Depth 4 $\to$ 4,085,603 nodes.
  * *FEN 3 (Fine 70):* Depth 5 $	o$ 1,936,906 nodes.

---

## 7. Ecosystem & 4-Step Optimization Epoch Sequence ($N \to N+1$)

Classical Texel tuning and evolutionary evaluation tournaments are obsolete because HalfKA NNUE absorbs static positional terms. Search parameters and dataset pipelines follow a 4-step epoch sequence:

```text
[Step 1: PyTorch/ROCm QAT] ──> [Step 2: In-Engine SPSA Tuning]
(Trains nnue_vN.bin on GPU)     (Recalibrates LMR/Futility for net)
                                           │
                                           ▼
[Step 4: Book Serialization] <── [Step 3: Self-Play Harvest]
(Exports octo_book.bin)          (Emits .binpack + Trajectory Trie)
```

1. **Step 1 (Offline QAT):** Trains `nnue_vN.bin` using PyTorch/ROCm on GPU via blended MSE loss balancing search vision ($\hat{y}$) and game outcome ($z_{\text{outcome}}$):
   $$\text{Loss} = \lambda \times \text{MSE}(\sigma(\hat{y}), \sigma(y_{\text{search}})) + (1 - \lambda) \times \text{MSE}(\sigma(\hat{y}), z_{\text{outcome}})$$
2. **Step 2 (In-Engine SPSA Tuning):** Executes `spsa-tune` **before** self-play to recalibrate `SearchParameters` (LMR tables, Futility margins, SEE thresholds, MTD(f) step size `mtdf_step_delta`, quantization grain `mtdf_quant_grain`) to match the new network's score distribution.
3. **Step 3 (Self-Play Harvest):** Executes `selftrain` to stream `.binpack` position archives to disk and populate the thread-safe in-memory trajectory prefix trie.
4. **Step 4 (Book Serialization):** Executes `buildbook` to apply epoch-gated filtering and minimum visit cutoffs (`min_visits`), serializing the trie into `octo_book.bin`.

---

## 8. Offline Utilities & Unit Testing Infrastructure

To maintain software reliability and algorithmic verification without bloating core runtime translation units, testing and optimization binaries reside in dedicated subdirectories:

### 1. Integrated Unit Test Suite (`src/tests/`):
* `test_bitboards.c`: Asserts 64-bit hardware intrinsics and rotated line-slicing attack maps.
* `test_chess.c`: Validates board clearing, piece placement, attack map generation, pin detection, FEN parsing, oriented piece extraction, and `octopus_board_check()` consistency.
* `test_movegens.c`: Validates 63 sub-generator bitfields, LSB index extraction, and 16-bit move scalar packing roundtrips.
* `test_moves.c`: Validates 16-bit move packing flags and state transitions.
* `test_perft.c`: Executes multi-depth Perft leaf count validation across standard benchmark positions.
* `test_prng.c`: Asserts 64-bit MT19937 period distribution and seed reproducibility.
* `test_tt.c`: Tests lockless 16-byte XOR transposition table reads, writes, and replacement scores.
* `test_zobrist.c`: Verifies incremental Zobrist hash updates across complex move sequences.

### 2. Standalone Optimization & Cryptographic Tools (`src/tools/`):
* `zobrist_seed_hunter.c`: A multi-threaded C11 Monte Carlo brute-force seed scanner designed to find optimal MT19937-64 seeds yielding balanced 50.0% bit-column density, maximized pairwise Hamming distance ($\ge 18$ bits), and zero 4-cycle XOR cancellations across the 792 static Zobrist keys.
* `zobrist_n6_cycle.c`: A 3+3 meet-in-the-middle verification tool generating cryptographic proof certificates verifying zero Zobrist key cycle cancellations up through $N \le 6$ triplet and sextuplet combinations.

---

## 9. Architectural System Subsystem Matrix

| Subsystem Domain | Standard Engine Architecture | Octopus / OctoPSSP Architecture |
| :--- | :--- | :--- |
| **Project Nomenclature** | Unified single engine name | **Octopus** (Ecosystem & Executable) / **OctoPSSP** (Core Search Kernel) |
| **Language Baseline** | Modern C++ with templates & constexpr | **Plain C11** for hardware transparency and L1i footprint discipline |
| **Color Handling** | Runtime checks (`if (side == WHITE)`) | **Compile-Time Color Specialization** (Macro file re-inclusion pattern & `PLAYER()` DSL) |
| **Layer 1 Subsystem** | Basic primitive typedefs | **Datatypes, History Stack (`StateInfo`), `DirtyLog` & Macro DSL** |
| **Layer 2 Subsystem** | Basic bitboard masks | **Rotated Line Slicing, 64-Bit MT19937 PRNG, 792 Zobrist Keys & Chess Helper Kernel (`chess.c`)** |
| **Layer 3 Subsystem** | Single global hash table | **Segregated TT & QTT Pools** (`TT_White`/`TT_Black` & `QTT_White`/`QTT_Black`) with QTT Spillover |
| **Layer 4 Subsystem** | Bulk move generation & sorting | **63-Label Computed GOTO Jump Table** + 4-Part Monolithic Templates via `_tzcnt_u64` & `_blsr_u64` |
| **Slider Bitboard Slicing** | Magic Bitboards | **Zero-Arithmetic Rotated Line Slicing** (`RANK`/`FILE`/`A1H8`/`A8H1`) |
| **Evaluation Model** | Monolithic NNUE on every move | **Perspective-Split HalfKA NNUE** with deferred `DirtyLog` updates |
| **NNUE Vector Acceleration** | AVX2 256-bit vector math | Native **AVX-512** SIMD intrinsics (`_mm512_dpbusd_epi32`) on AMD Zen 5 |
| **MTD(f) Score Stability** | Continuous unquantized centipawns | **Score Step Quantization** (`score & ~0x03`) to prevent iteration thrashing |
| **External Control Layer** | Synchronous stdin polling | **Asynchronous I/O Reader Thread** polling atomic flags & "Stage 0" book gateway |
| **Build Traceability** | Standard incremental Makefile | **Cryptographic SHA-256 Source Hashing Pass** embedded in Makefile clean & build pipeline |
| **Testing Infrastructure** | Scattered test files | **Dedicated `src/tests/` harness & `src/tools/` offline optimization utilities** |
