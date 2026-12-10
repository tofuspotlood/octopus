# Architectural Design Overview: Octopus & OctoPSSP

> \*\*Target Audience Notice:\*\* This document is the primary technical specification for AI coding agents and human developers building or maintaining the \*\*Octopus\*\* ecosystem and the \*\*OctoPSSP\*\* search kernel. All coding agents MUST adhere strictly to the invariants, conventions, microarchitectural boundaries, and compilation hierarchies detailed herein.

\---

## 1\. Executive Summary, System Taxonomy & Nomenclature Invariants

To enforce clean systems engineering, modularity, and unambiguous architectural boundaries, the codebase strictly distinguishes between the overarching software ecosystem and the internal search engine kernel:

* **Octopus (The Ecosystem & Executable Target):** Refers to the top-level project identity, repository name, compiled CLI/UCI executable binary (`octopus`), and post-compilation ecosystem suite. This encompasses:

  * Root CLI entry point (`src/octopus.c`) and centralized text catalog (`src/strings.h` / `src/strings.c`).
  * Universal Chess Interface control gateway (`src/uci/uci.h` / `src/uci/uci.c`).
  * Database & Probing Subsystem (`src/books/opening_book.h` / `.c` and `src/books/tablebase.h` / `.c`).
  * Offline PyTorch/ROCm **Quantization-Aware Training (QAT)** pipelines (`nnue_vN.bin`).
  * In-engine **Simultaneous Perturbation Stochastic Approximation (SPSA)** search hyperparameter tuner (`spsa-tune` in `src/training/spsa_tune.h` / `.c`).
  * Multi-threaded self-play trajectory harvester (`selftrain` in `src/training/self_play.h` / `.c`) emitting `.binpack` position archives.
  * Binary opening book prefix-trie serializer (`buildbook` in `src/training/book_builder.h` / `.c` emitting `octo_book.bin`).
* **OctoPSSP (The Core Search Engine Kernel):** Refers explicitly to the internal multi-threaded search engine kernel (Layers 1–6 within `src/octopssp/`). The name **OctoPSSP** stands for **Octo (8-way) Parallel Split-Staged Probing**, capturing its core technical mechanics:

  * **Parallel Split-Staged MTD(f)** zero-window search driver ($\alpha = \gamma - 1, \beta = \gamma$).
  * **Compile-Time Color Specialization** to eliminate runtime side-to-move branching and protect L1 instruction cache (L1i) locality.
  * $O(1)$ hardware **LSB 4-Stage MovePicker** dispatch matrix driven by single-cycle hardware trailing-zero count intrinsics (`_tzcnt_u64`).
  * Color-partitioned, lockless `TT_White` / `TT_Black` and `QTT_White` / `QTT_Black` transposition memory pools.

### Strictly Enforced Nomenclature & Coding Rules:

1. **Deprecated Terminology:** The term `"OctoPuSSP"` is strictly deprecated across all source code, headers, comments, documentation, and agent prompts. Use **OctoPSSP** exclusively for the search kernel.
2. **C Baseline & Formatting:** All kernel code is written in plain **C11** (compiled with `-std=c11`). All identifiers (types, variables, functions, constants, macros, and file names) MUST use strict `snake_case`. CamelCase and PascalCase are forbidden.
3. **Module Namespacing:** Internal search engine headers, exported functions, and data structures within `src/octopssp/` MUST be prefixed with `octopssp_` (e.g., `octopssp_search.h`, `octopssp_search()`).
4. **String Catalog Management:** Plain-text string literals MUST NOT be embedded directly inside core translation units. All user-facing text, CLI help strings, UCI output lines, and diagnostic messages MUST be routed through the centralized message catalog in `src/strings.h` and `src/strings.c` via `msg_id_t` enums.

\---

## 2\. Core Architectural Philosophy & Hardware Profile

### Language Baseline & Software Heritage

OctoPSSP evolves from the historical S.M.A.R.T. lineage (co-authored by Menno Knol / *tofus* and Steven Ottenhoff / *steffo* in 1997+) and its multi-threaded successor concept DeepSmart. The kernel is implemented entirely in **plain C11** to eliminate C++ object-oriented abstraction overhead, virtual function table lookups, dynamic allocation churn, and uncontrolled template expansion bloat. Plain C11 guarantees deterministic control over machine instruction layout, CPU register allocation, and L1 instruction cache (L1i) footprint.

### Target Silicon Profile (AMD Zen 5 "Strix Halo")

The engine is specifically engineered for high-performance workstation topology centered on the **AMD AI Max+ 395 ("Strix Halo")** microarchitecture:

* **Compute Topology:** 16 homogeneous Zen 5 physical cores (32 SMT threads), featuring **1 MiB L2 cache per core**, **64 MiB total L3 cache** (32 MiB per 8-core CCX), and **32 KiB 8-way L1 instruction cache (L1i)** per core.
* **Memory Subsystem:** 128 GB LPDDR5X-8000 unified memory delivering 256 GB/s memory bandwidth, eliminating memory bus bottlenecks during concurrent multi-threaded transposition table probing. System memory is allocated using Linux HugePages via `mmap` with `MADV_HUGEPAGE` (or Win32 `VirtualAlloc` with `MEM_LARGE_PAGES` on Windows) to minimize Translation Lookaside Buffer (TLB) misses.
* **SIMD Vector Execution:** Full-width native **AVX-512 and AVX-VNNI SIMD execution**, executing 32 signed 16-bit integer (`int16_t`) vector operations per clock cycle via `_mm512_add_epi16`, `_mm512_sub_epi16`, and `_mm512_dpbusd_epi32`.
* **Offline GPU Acceleration:** Integrated Radeon 8060S graphics (40 RDNA 3.5 Compute Units) sharing unified memory via ROCm/PyTorch for offline Quantization-Aware Training (QAT) of HalfKA NNUE weights.

\---

## 3\. The 7-Layer Bottom-Up Compilation Hierarchy

To guarantee zero circular header dependencies, maintain modular translation units, and protect strict compilation boundaries, the codebase is organized into seven distinct layers:

```text
┌─────────────────────────────────────────────────────────────────────────┐
│              Layer 7: UCI & Control Layer (src/uci/uci.c)               │
│       Asynchronous I/O Reader Thread, Command Parser, Stage 0 Book     │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│               Layer 6: Search Kernel (src/octopssp/search.c)            │
│        Parallel Split-Staged MTD(f), Lazy SMP, Zero-Window Search       │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│              Layer 5: Evaluation Pipeline (src/octopssp/eval.c)         │
│        Perspective-Split Lazy NNUE, Finny Tables, StateInfo Diffs       │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│             Layer 4: MovePicker & Driver (src/octopssp/moves.c)         │
│        Stateful MovePicker<C>, O(1) LSB Dispatcher, SEE Filtering       │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│              Layer 3: Segregated TTs (src/octopssp/tt.c / qtt.c)        │
│        TT_White/TT_Black & QTT_White/QTT_Black, Lockless 16-Byte XOR    │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│              Layer 2: Bitboard Substrate (src/octopssp/bitboards.c)     │
│        Zero-Arithmetic Line Slicing (RANK/FILE/A1H8/A8H1), 2D Rays      │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│               Layer 1: Datatypes & Stack (src/octopssp/datatypes.h)     │
│        Primitive Bit-Packed Aliases, StateInfo Stack, DirtyLog          │
└─────────────────────────────────────────────────────────────────────────┘
```

\---

### Layer 1: DATATYPES (`src/octopssp/datatypes.h` / `types.h`)

Establishes fixed-width primitive bit-packed type aliases (`bitboard`, `Square`, `PieceType`, `Move`, `BoundType`) and the ply-indexed `StateInfo` history stack.

#### The `StateInfo` History Stack Layout:

Allocated per ply on the search stack to track non-invertible state mutations required for making and unmaking moves:

* **Game Rules & History:** Tracks `halfmove_clock` (50-move rule counter), 4-bit castling state (16 states), en-passant file target square, captured piece type, and the 64-bit Zobrist hash key.
* **Deferred NNUE `DirtyLog`:** Contains `dirty_num` (1 to 3 modified pieces) alongside static arrays `piece\\[]`, `from_sq\\[]`, and `to_sq\\[]`. During move execution (`make_move`), modified piece coordinates are logged into `DirtyLog` with **zero SIMD vector overhead**, deferring feature accumulator updates until Stage 4 leaf nodes.

\---

### Layer 2: BITBOARDS (`src/octopssp/bitboards.h` / `bitboards.c`)

Provides 64-bit hardware intrinsics (`_tzcnt_u64`, `_blsr_u64`, `__popcnt64`) and precomputed **zero-arithmetic rotated line-slicing macros**.

#### Zero-Arithmetic Line Slicing Mechanics:

Rather than utilizing multiplier-based magic bitboards or iterative bit-stepping loops, OctoPSSP extracts 8-bit line occupancy state vectors in $O(1)$ time by operating across primary (`all_pieces`) and rotated bitboards (`file_pieces`, `a1h8_pieces`, `a8h1_pieces`):

* **Rank Slicing (`RANK_VECTOR`):** Extracts the horizontal 8-bit rank vector directly from `all_pieces`:
$$	ext{RANK_VECTOR}(a, b) = \left(\left(b
ightarrow	ext{all_pieces} \gg (a \ & \ \sim 7)
ight) \ & \ 	ext{0xff}
ight)$$
* **File Slicing (`FILE_VECTOR`):** Queries `file_pieces` (where files occupy contiguous 8-bit bytes) using precomputed shift array `file_shr\\[a]`:
$$	ext{FILE_VECTOR}(a, b) = \left(\left(b
ightarrow	ext{file_pieces} \gg 	ext{file_shr}\[a]
ight) \ & \ 	ext{0xff}
ight)$$
* **Diagonal Slicing (`A1H8_VECTOR` & `A8H1_VECTOR`):** Extracts main diagonal and anti-diagonal occupancy vectors using rotated bitboards (`a1h8_pieces`, `a8h1_pieces`), shift tables (`a1h8_shr\\[]`), and length-masking arrays (`a1h8_mask\\[]`):
$$	ext{A1H8_VECTOR}(a, b) = \left(\left(b
ightarrow	ext{a1h8_pieces} \gg 	ext{a1h8_shr}\[a]
ight) \ & \ 	ext{a1h8_mask}\[a]
ight)$$
$$	ext{A8H1_VECTOR}(a, b) = \left(\left(b
ightarrow	ext{a8h1_pieces} \gg 	ext{a8h1_shr}\[a]
ight) \ & \ 	ext{a8h1_mask}\[a]
ight)$$

#### Direct 2D Ray Attack Lookups:

Extracted 8-bit line occupancy vectors serve as direct array indices (0 to 255) into precomputed 2D ray attack tables, computing slider attacks completely branchlessly:

* **Rook Attacks:** `(\*rank_attacks)\\[RANK_VECTOR(f, brd)]\\[f] | (\*file_attacks)\\[FILE_VECTOR(f, brd)]\\[f]`
* **Bishop Attacks:** `(\*a1h8_attacks)\\[A1H8_VECTOR(f, brd)]\\[f] | (\*a8h1_attacks)\\[A8H1_VECTOR(f, brd)]\\[f]`
* **Queen Attacks:** Bitwise OR combining all four slicing ray lookups.

#### Pin-Aware Pseudo-Legal Generation:

At node entry, slicing vectors calculate `pinned_pieces` and checker rays once. Non-king moves by unpinned pieces when not in check are guaranteed legal by construction. Pinned piece attack target masks are bitwise ANDed with `ray_between\\[king_sq]\\[pinner_sq]`, preventing illegal moves from ever being generated.

\---

### Layer 3: TRANSPOSITION TABLES (`src/octopssp/tt.h` / `.c`, `qtt.h` / `.c`)

#### 1\. Main Transposition Tables (`TT_White` & `TT_Black`):

Mainline search memory ($d \ge 1$) is physically split into two independent color pools:

* **Working Set Isolation:** `mtd_search_white()` exclusively probes and writes to `TT_White`, while `mtd_search_black()` exclusively accesses `TT_Black`. High-frequency tactical churn on White's plies cannot evict stable positional evaluation bounds or Principal Variation (PV) continuations stored for Black.
* **Zero Side-to-Move Payload Bits:** Table selection is resolved implicitly by the specialized search caller, allowing the side-to-move bit to be omitted entirely from entry payloads and Zobrist hash keys.
* **Lockless 16-Byte XOR Entry Verification:** Entries use 16-byte aligned structures grouped into 4-entry associative buckets per 64-byte cache line. Threads verify entry integrity without mutex locks via `key_xor_data == zobrist_key ^ payload_64`. Torn mid-read entries trigger an immediate cache miss without corrupting search bounds.
* **Replacement Policy:** Replacement target selection uses an age-decay depth formula:
$$	ext{Replacement Score} = 	ext{depth} - 6 	imes \Delta	ext{generation}$$

#### 2\. Color-Split Quiescent Transposition Tables (`QTT_White` & `QTT_Black`):

Allocates dedicated memory pools (2 GB–4 GB) for Stage 4 quiescence search ($d \le 0$):

* **Absolute PV Protection:** Stage 4 qsearch writes are restricted to `QTT_White` and `QTT_Black`, isolating transient leaf evaluations from `TT_White` and `TT_Black`.
* **64-Bit Payload Packing:** Encodes move (16 bits), score (16 bits), static_eval (16 bits), signed qsearch depth (8 bits), bound_type (2 bits), and generation (6 bits).
* **Safe Inter-Table Seeding:** Mainline search ($d \ge 1$) probing `TT_White` or `TT_Black` can safely probe `QTT_White` or `QTT_Black` on a miss **strictly to extract** `tt_move` for MovePicker Stage 1 seeding, completely ignoring the QTT score and depth bounds to prevent quiescence evaluation leakage.

\---

### Layer 4: MOVE GENERATION & DRIVER (`src/octopssp/movegens.h` / `.c`, `moves.h` / `.c`)

#### Hardware $O(1)$ LSB Dispatcher & Generator State Machine:

Move generation coordinates across three data structures within the stack-allocated `MovePicker<C>` frame:

1. `generator_bitfield`: A 64-bit integer mask tracking active move generator categories.
2. `GeneratorTable`: Precompiled array of 63 specialized atomic sub-generator function pointers (`white_gen_routines\\[63]` / `black_gen_routines\\[63]`).
3. State Machine Cursors (`froms` & `tos`): Bitboards tracking active source pieces and destination target squares.

```text
┌─────────────────────────────────────────────────────────┐
│  Active Generator Mask (state->generator_bitfield)      │
│  \\[ 0000 ... 00100000 ]  (e.g., Bit 5 Active)            │
└────────────────────────────┬────────────────────────────┘
                             │
                             ▼  Hardware Trailing Zero Count (_tzcnt_u64)
┌─────────────────────────────────────────────────────────┐
│  generator_index = _tzcnt_u64(active_mask)  -> Index 5  │
└────────────────────────────┬────────────────────────────┘
                             │
                             ▼  O(1) Direct Pointer Jump
┌─────────────────────────────────────────────────────────┐
│  GeneratorTable\\[index](brd, state)                      │
│  (Executes atomic routine, populates 'froms' & 'tos')   │
└────────────────────────────┬────────────────────────────┘
                             │
                             ▼  Atomic Selection & Reset (_blsr_u64)
┌─────────────────────────────────────────────────────────┐
│  Extract target square from 'tos', advance cursor       │
│  If 'tos' & 'froms' exhausted -> _blsr_u64(active_mask) │
└─────────────────────────────────────────────────────────┘
```

#### Dispatch Protocol Step-by-Step:

1. **LSB Index Extraction:** The dispatcher queries `generator_bitfield` using `_tzcnt_u64`, extracting the lowest set bit index in 1 CPU cycle.
2. **$O(1)$ Pointer Jump:** Uses the integer index to jump directly into `GeneratorTable\\[index]` without executing switch-case branch comparison trees (\~6 branches saved on average):
$$	ext{Target Routine} = 	ext{GeneratorTable}\left\[	ext{_tzcnt_u64}(	ext{generator_bitfield})
ight]$$
3. **Atomic Move Retrieval:** The invoked micro-generator populates `froms` and `tos`. Destination squares are extracted via `_tzcnt_u64(tos)` and cleared via `_blsr_u64(tos)`.
4. **Generator Exhaustion:** When `tos == 0` and `froms == 0`, the dispatcher clears that generator's bit from the mask using `_blsr_u64(active_mask)` and loops to the next set bit.
5. **BTB Misprediction Fallback:** If Branch Target Buffer (BTB) mispredictions occur on indirect function pointer calls, the engine supports a precompiled computed gotos fallback (`goto \*labels\\[index]` via `&&labels\\[index]`) inside monolithic stage functions.

#### The 4-Stage Move Filtering Pipeline:

* **Stage 1 (PVS / PV Candidate Zone):** Evaluates $d \ge 1$ mainline nodes. Probes hash moves from TT/QTT, Killer slots, and History heuristics. The primary PV candidate move is searched first under the active zero-window.
* **Stage 2 (Tactical Captures & Promotions):** Dispatches atomic capture and promotion generators (indices 0..40) filtered by Static Exchange Evaluation (`see_ge<C>(pos, move, 0)`).
* **Stage 3 (Quiet Pushes & Piece Steps):** Dispatches atomic quiet generators (indices 41..62) for non-capturing pawn pushes and piece steps, deduplicating moves previously evaluated in Stage 1.
* **Stage 4 (Quiescence & Evasions):** Triggered when $d \le 0$ or `in_check == true`. Generates dedicated check evasions or stand-pat captures filtered by SEE.

\---

### Layer 5: EVALUATION PIPELINE (`src/octopssp/eval.h` / `eval.c`)

#### Perspective-Split Lazy HalfKA NNUE Architecture:

Replaces classical hand-crafted evaluation terms with a localized, highly vectorized HalfKA NNUE evaluated strictly at Stage 4 leaf nodes.

#### 1\. Topology & Quantized Activation:

* **HalfKA Feature Space:** $768 	imes K_{	ext{buckets}}$ sparse binary inputs encoding friendly and enemy piece placements relative to the side-to-move's king bucket, utilizing horizontal king-side mirroring to halve feature space.
* **Dual Perspective Accumulators:** Two independent 256-element signed 16-bit integer (`int16_t`) arrays (`accumulator\\[WHITE]` and `accumulator\\[BLACK]`).
* **Network Topology:** Concatenates both accumulators $\[	ext{accumulator}\[C], 	ext{accumulator}\[\sim C]]$ (512 `int16_t` values), feeding a quantized dense architecture:
$$	ext{Input } (768 	imes K_{	ext{buckets}} 	o 256) 	imes 2 \longrightarrow 	ext{Layer 1 } (512 	o 32) \longrightarrow 	ext{Layer 2 } (32 	o 1)$$
* **Activation Function:** **Squared Clipped ReLU** ($	ext{clamp}(x, 0, 127)^2$), enabling SIMD bit-shift and integer dot-product math.

#### 2\. Deferred Accumulator Reconciliation & Inference:

1. **Zero Cycles Paid on Cutoffs:** During search traversal (Stages 1–3), `make_move` performs no SIMD vector additions, merely logging up to 3 modified piece tuples into `StateInfo.dirty_log`. Nodes triggering early beta cutoffs pay **zero SIMD vector cycles**.
2. **Leaf Reconciliation (`refresh_accumulator`):** When `evaluate<C>()` is invoked in Stage 4 ($d \le 0$), it checks if the accumulator is clean:

   * *Same King Bucket:* Walks backward up the `StateInfo` stack to the nearest clean ancestor node and applies incremental SIMD vector updates:
$$	ext{Accumulator}*{	ext{new}} = 	ext{Accumulator}*{	ext{old}} + \sum 	ext{Weights}(	ext{added}) - \sum 	ext{Weights}(	ext{removed})$$
   * *King Bucket Changed:* Retrieves the king's bucket entry from `FinnyTable` cache and performs a direct vector refresh.
3. **SIMD Forward Inference Pass:** Activates features via Squared Clipped ReLU and computes quantized dot products through dense layers using AVX-512 `_mm512_dpbusd_epi32` (or AVX2 `_mm256_maddubs_epi16`) in under 25 nanoseconds.
4. **Score Step Quantization:** Raw centipawn outputs are step-quantized (`score & \\~0x03`) to dampen evaluation granularity, preventing MTD(f) zero-window search thrashing.

\---

### Layer 6: SEARCH ENGINE KERNEL (`src/octopssp/search.h` / `search.c`)

#### Parallel Split-Staged MTD(f) Search Framework:

Driven by **Parallel Split-Staged MTD(f)**, converging on exact minimax scores through repeated zero-window null searches ($

lpha = \gamma - 1,eta = \gamma$) around a candidate guess $\gamma$.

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

* **Root Convergence & Iteration Protection:** The driver loop narrows evaluation bounds until $	ext{lowerbound} == 	ext{upperbound}$. To guarantee wall-clock termination, a hard pass-count ceiling is enforced, falling back to an aspiration window pass if zero-window convergence stalls.
* **Stage-1 PVS Integration:** PVS logic is strictly isolated to **Stage 1**. The primary PV move is searched first under the active zero-window, while Stages 2 and 3 execute secondary scout checks.
* **Lazy SMP Parallelism:** Scaled across 16 Zen 5 physical cores (32 SMT threads). Worker threads run with thread-local heuristic tables (Killers, Countermoves, History) and staggered starting depths to prevent cross-core cache line thrashing.
* **Atomic Control Signaling:** Worker threads run lock-free, polling atomic control flags (`stop_flag`, `atomic_gamma`) every 2,048 nodes.
* **Draw Mechanics (`is_draw`):** Evaluates 50-move rule (`halfmove_clock >= 100`) and 2-fold/3-fold repetition along the search path at node entry. Stalemate is evaluated upon MovePicker exhaustion when `in_check == false`.
* **Triangular Array PV Tracking:** Thread-local 2D triangular array `pv_table\\[MAXDEPTH]\\[MAXDEPTH]` captures principal variations during stack unwinding. Upon completing root iteration $D$, the PV is stashed in `completed_root_pv`, guaranteeing 100% immunity to TT eviction or mid-search time aborts.

\---

### Layer 7 & Probing Subsystem (`src/uci/`, `src/books/`)

#### Probing Subsystem (`src/books/`):

* **Opening Book Reader (`src/books/opening_book.h` / `.c`):** Manages `octo_book.bin` via `mmap` for instant disk lookups with temperature-scaled move selection:
$$P(	ext{move}_i) =
rac{N_i^{1/	au}}{\sum_j N_j^{1/	au}}$$
* **Endgame Tablebases (`src/books/tablebase.h` / `.c`):** Manages Syzygy WDL/DTZ endgame tablebase probing, LRU caching, and search integration.

#### UCI Protocol & Stage 0 Gateway (`src/uci/uci.h` / `.c`):

Runs an asynchronous stdin reader thread. Evaluates **Stage 0 skip conditions** inside `uci.c` prior to invoking the search kernel:

* **Skip Conditions:** `own_book == false`, `game_ply > book_depth`, root position `in_check == true`, or explicit search constraints (`searchmoves`, `infinite`, `target_depth`, `nodes`).
* **Gateway Fallthrough:** On a book hit, outputs `bestmove` immediately (\~0.01 ms latency); on a miss or skip, falls through cleanly into `octopssp_search()`.

\---

## 4\. Header Inclusion & One-Way Dependency Matrix

Dependencies flow strictly top-down to eliminate circular references:

```text
src/octopus.c
   ├──> src/strings.h  (Centralized String Catalog & Logging)
   ├──> src/uci/uci.h  (Layer 7: UCI Protocol & Gateway Router)
   │       ├──> src/books/opening_book.h  (Probes octo_book.bin)
   │       └──> src/octopssp/datatypes.h
   ├──> src/books/tablebase.h  (Global Tablebase Initialization)
   ├──> src/training/spsa_tune.h, self_play.h, book_builder.h  (Ecosystem Suite)
   │       └──> src/octopssp/search.h  (Invokes engine kernel for batch games)
   └──> src/octopssp/search.h  (Layer 6: OctoPSSP Core Kernel)
           ├──> src/books/tablebase.h  (Deep Search Tablebase Probes)
           └──> src/octopssp/eval.h  (Layer 5: HalfKA NNUE)
                   └──> src/octopssp/moves.h  (Layer 4B: MovePicker & Driver)
                           └──> src/octopssp/movegens.h  (Layer 4A: 63 Sub-Generators)
                                   └──> src/octopssp/qtt.h & tt.h  (Layer 3: Transposition Tables)
                                           └──> src/octopssp/bitboards.h  (Layer 2: Bitboard Substrate)
                                                   └──> src/octopssp/datatypes.h  (Layer 1: Primitives & StateInfo)
```

\---

## 5\. Microarchitectural Discipline & Compile-Time Color Specialization

### File Re-Inclusion Pattern in Plain C11

To eradicate dynamic side-to-move checks without C++ templates, OctoPSSP uses the **C Preprocessor File Re-Inclusion Pattern**:

1. `search_impl.h`: Contains generic search logic using macro specialization (`SPECIALIZE(mtd_search)`).
2. `search.c`: Defines color context macros and includes `search_impl.h` twice:

```c
/\* src/octopssp/search.c \*/
#include "search.h"
#include "macro_utils.h"

/\* 1. Compile White Path \*/
#define COLOR_NAME white
#define OPPOSITE_NAME black
#include "search_impl.h"
#undef COLOR_NAME
#undef OPPOSITE_NAME

/\* 2. Compile Black Path \*/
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
4. **L1 Instruction Cache (L1i) Footprint Discipline:** Duplicating code paths is kept within the 32 KiB L1i capacity per core via selective function inlining, $O(1)$ LSB dispatch, and segregated transposition memory.

\---

## 6\. AI Coding Agent Guardrail Contract & CI Quality Gates

To prevent AI coding agents from "idiomatically refactoring" hardware optimizations into generic abstraction layers, the codebase enforces a 3-tier contract:

### Tier 1: Repository Specification (`AGENTS.md`)

Root contract file explicitly forbidding agents from altering:

* Compile-time color specialization.
* Callee-side return sign inversion (`neg eax`).
* $O(1)$ LSB hardware bitfield dispatch (`_tzcnt_u64`).
* Zero-arithmetic line-slicing macros (`RANK_VECTOR`, `FILE_VECTOR`, `A1H8_VECTOR`, `A8H1_VECTOR`).
* Deferred NNUE `DirtyLog` accumulator updates.
* Lockless 16-byte XOR transposition table entries.

### Tier 2: Source-Level `// INVARIANT:` Inline Annotations

Inline comment tags attached directly to micro-optimized code blocks, detailing the exact hardware assembly, register allocation, or L1i cache behavior being protected.

### Tier 3: Automated Verification Gates in CI

* **`-DVERIFY_STATE` Debug Flag:** State-asserting Perft flag that recalculates 64-bit generator bitfields and Zobrist keys from scratch after every `make_move` / `unmake_move` call to assert exact equality against incremental state.
* **Automated `objdump -d` Disassembly Inspection:** CI script that inspects compiled binaries for hot-loop regressions, checking for unexpected stack frame allocations, register spills, or dynamic conditional branches (`jcc`).

\---

## 7\. Ecosystem & 4-Step Optimization Epoch Sequence ($N 	o N+1$)

Classical Texel tuning and evolutionary evaluation tournaments are obsolete because HalfKA NNUE absorbs static positional terms. Search parameters and dataset pipelines follow a 4-step epoch sequence:

```text
\\[Step 1: PyTorch/ROCm QAT] ──> \\[Step 2: In-Engine SPSA Tuning]
(Trains nnue_vN.bin on GPU)     (Recalibrates LMR/Futility for net)
                                           │
                                           ▼
\\[Step 4: Book Serialization] <── \\[Step 3: Self-Play Harvest]
(Exports octo_book.bin)          (Emits .binpack + Trajectory Trie)
```

1. **Step 1 (Offline QAT):** Trains `nnue_vN.bin` using PyTorch/ROCm on GPU via blended MSE loss balancing search vision ($\hat{y}$) and game outcome ($z_{	ext{outcome}}$):
$$\mathcal{L} = \lambda \cdot 	ext{MSE}\left(\sigma(\hat{y}), \sigma(y_{	ext{search}})
ight) + (1 - \lambda) \cdot 	ext{MSE}\left(\sigma(\hat{y}), z_{	ext{outcome}}
ight)$$
2. **Step 2 (In-Engine SPSA Tuning):** Executes `spsa-tune` **before** self-play to recalibrate `SearchParameters` (LMR tables, Futility margins, SEE thresholds, MTD(f) step size `mtdf_step_delta`, quantization grain `mtdf_quant_grain`) to match the new network's score distribution.
3. **Step 3 (Self-Play Harvest):** Executes `selftrain` to stream `.binpack` position archives to disk and populate the thread-safe in-memory trajectory prefix trie.
4. **Step 4 (Book Serialization):** Executes `buildbook` to apply epoch-gated filtering and minimum visit cutoffs (`min_visits`), serializing the trie into `octo_book.bin`.

\---

## 8\. Architectural System Subsystem Matrix

|Subsystem Domain|Standard Engine Architecture|Octopus / OctoPSSP Architecture|
|-|-|-|
|**Project Nomenclature**|Unified single engine name|**Octopus** (Ecosystem & Executable) / **OctoPSSP** (Core Search Kernel)|
|**Language Baseline**|Modern C++ with templates & constexpr|**Plain C11** for hardware transparency and L1i footprint discipline|
|**Color Handling**|Runtime checks (`if (side == WHITE)`)|**Compile-Time Color Specialization** (Macro file re-inclusion pattern)|

|**Search Framework**|Iterative Deepening PVS + Aspiration|**Parallel Split-Staged MTD(f)** via zero-window null searches ($|lpha = \gamma - 1,eta = \gamma$)|
|-|-|-|-|

|**Transposition Memory**|Single unified global hash table|**Segregated TT & QTT Pools** (`TT_White`/`TT_Black` & `QTT_White`/`QTT_Black`)|
|-|-|-|
|**TT Entry Synchronization**|Mutex locks or unverified reads|**Lockless 16-Byte XOR Verification** (`key_xor_data == zobrist ^ payload`)|
|**Move Generation**|Bulk generation into flat array + sorting|**$O(1)$ LSB Hardware Bitfield Dispatch** via `_tzcnt_u64` & 63 sub-generators|
|**Slider Bitboard Slicing**|Magic Bitboards|**Zero-Arithmetic Rotated Line Slicing** (`RANK`/`FILE`/`A1H8`/`A8H1`)|
|**Evaluation Model**|Monolithic NNUE on every move|**Perspective-Split HalfKA NNUE** with deferred `DirtyLog` updates|
|**NNUE Vector Acceleration**|AVX2 256-bit vector math|Native **AVX-512** SIMD intrinsics (`_mm512_dpbusd_epi32`) on AMD Zen 5|
|**MTD(f) Score Stability**|Continuous unquantized centipawns|**Score Step Quantization** (`score & \\~0x03`) to prevent iteration thrashing|
|**External Control Layer**|Synchronous stdin polling|**Asynchronous I/O Reader Thread** polling atomic flags & "Stage 0" book gateway|

