# Octopus Chess Engine Ecosystem

**Octopus** is a high-performance, hardware-transparent chess engine ecosystem designed from the ground up for modern workstations featuring **AMD Zen 5 ("Strix Halo")** microarchitectures. Built entirely in C11 using strict `snake\_case` naming conventions, the project pairs an advanced neural evaluation pipeline with multi-threaded zero-window search drivers, hardware-accelerated bitboard manipulation routines, and lockless memory pools.

\---

## 🐙 System Taxonomy: Ecosystem vs. Search Kernel

To maintain strict modularity and clear architectural boundaries, the codebase enforces a fundamental distinction between the overarching software ecosystem and the internal search engine kernel:

* **Octopus (The Ecosystem \& Executable Target):** Refers to the overarching project title, repository name, compiled CLI/UCI executable binary target (`octopus`), and post-compilation ecosystem suite. This includes:

  * Offline PyTorch/ROCm **Quantization-Aware Training (QAT)** pipelines (`nnue\_vN.bin`).
  * The in-engine **Simultaneous Perturbation Stochastic Approximation (SPSA)** search hyperparameter tuner (`spsa-tune`).
  * Multi-threaded self-play trajectory harvesting (`selftrain`) emitting `.binpack` position archives.
  * Binary opening book prefix-trie serialization (`buildbook` producing `octo\_book.bin`).
* **OctoPSSP (The Core Search Kernel):** Refers explicitly to the internal multi-threaded C11 search engine kernel (Layers 1–6). The name **OctoPSSP** stands for **Octo (8-way) Parallel Split-Staged Probing**, reflecting its core mechanics:

  * **Parallel Split-Staged MTD(f)** zero-window search driver ($\\alpha = \\gamma - 1, \\beta = \\gamma$).
  * **Compile-Time Color Specialization** to eliminate runtime side-to-move branching and protect L1 instruction cache (L1i) locality.
  * $O(1)$ hardware **LSB 4-Stage MovePicker** dispatch matrix driven by `\_tzcnt\_u64`.
  * Color-partitioned, lockless `TT\_White` / `TT\_Black` and `QTT\_White` / `QTT\_Black` transposition memory pools.

*(Note: In accordance with project naming specifications, the term "OctoPuSSP" is deprecated across all engine components).*

\---

## 🏛️ Core Architectural Pillars \& Target Hardware Profile

1. **Target Silicon Optimization:** Engineered specifically for 16-core AMD Zen 5 processors (AMD AI Max+ 395) featuring 1 MiB L2 cache per core, 64 MiB total L3 cache, and 32 KiB 8-way L1 instruction cache (L1i) per core. Memory allocation uses Linux HugePages via `mmap(MADV\_HUGEPAGE)` to minimize Translation Lookaside Buffer (TLB) misses.
2. **Zero-Arithmetic Bitboard Slicing:** Computes slider attack vectors in $O(1)$ time using precomputed rotated bitboard line-slicing macros (`RANK\_VECTOR`, `FILE\_VECTOR`, `A1H8\_VECTOR`, `A8H1\_VECTOR`) without multiplier-based magic bitboard arithmetic.
3. **Perspective-Split HalfKA NNUE:** Evaluates positional intuition at Stage 4 leaf nodes using a $768 \\times K\_{\\text{buckets}} \\to 256 \\times 2 \\to 32 \\to 1$ quantized architecture. Search tree traversal logs dirty piece diffs (`DirtyLog`) with zero SIMD overhead, deferring native AVX-512 vector diffs (`\_mm512\_add\_epi16`, `\_mm512\_sub\_epi16`, `\_mm512\_dpbusd\_epi32`) strictly to leaf nodes.
4. **Score Step Quantization:** Dampens raw neural network outputs (`score \& \~0x03`) to reduce MTD(f) zero-window re-search pass counts by 50–75%.
5. **Stage 0 Opening Book Gateway:** Resolves opening book probing inside `src/uci/uci.c` prior to invoking the search kernel, delivering \~0.01 ms hit latencies without polluting internal transposition tables.

\---

## 📁 Repository Directory Structure

```text
octopus/
├── Makefile                        <-- Out-of-tree C11 build configuration (-O3, -march=znver5, -flto, -pthread)
├── README.md                       <-- Project documentation, architectural guidelines \& build steps
├── docs/                           <-- Technical specifications \& design documentation
│   ├── architecture\_overview.md    <-- System design overview \& 7-layer compilation hierarchy
│   └── move\_picker\_matrix.md       <-- 4-Stage MovePicker \& LSB dispatch matrix specification
├── tests/                          <-- Standalone perft, unit, \& database test harnesses
│   ├── test\_bitboards.c            <-- Zero-arithmetic line-slicing \& ray lookup verification
│   ├── test\_movegens.c             <-- Perft suite \& 63 sub-generator bitmask alignment
│   ├── test\_tt.c                   <-- Lockless 16-byte XOR transposition table verification
│   └── test\_books.c                <-- Opening book (mmap/trie) \& tablebase probe test harness
└── src/
    ├── octopus.c                   <-- Main executable entry point, CLI flag parser \& HugePages setup
    ├── strings.h                   <-- Centralized message catalog header (project-wide)
    ├── strings.c                   <-- Text literals table \& print dispatchers
    │
    ├── octopssp/                   <-- Core Search Engine Kernel (Layers 1–6)
    │   ├── datatypes.h / types.h   <-- Layer 1: Primitives, StateInfo history stack, DirtyLog
    │   ├── bitboards.h             <-- Layer 2: Bitboard intrinsics \& line-slicing macro declarations
    │   ├── bitboards.c             <-- Layer 2: Precomputed 2D ray attack \& line lookups
    │   ├── tt.h                    <-- Layer 3: Segregated TT\_White \& TT\_Black pool layouts
    │   ├── tt.c                    <-- Layer 3: Lockless XOR main TT probe \& write routines
    │   ├── qtt.h                   <-- Layer 3: Segregated QTT\_White \& QTT\_Black pool layouts
    │   ├── qtt.c                   <-- Layer 3: Lockless XOR Quiescent TT probe \& write routines
    │   ├── movegens.h              <-- Layer 4A: Declarations for 63 atomic sub-generators
    │   ├── movegens.c              <-- Layer 4A: 63 Micro-generators \& master dispatch tables
    │   ├── moves.h                 <-- Layer 4B: MovePicker<C> struct \& move execution declarations
    │   ├── moves.c                 <-- Layer 4B: make\_move/unmake\_move, is\_legal, LSB dispatch loop
    │   ├── eval.h                  <-- Layer 5: HalfKA NNUE weights \& accumulator definitions
    │   ├── eval.c                  <-- Layer 5: Deferred SIMD vector reconciliation \& leaf inference
    │   ├── search.h                <-- Layer 6: MTD(f) zero-window driver \& Lazy SMP declarations
    │   └── search.c                <-- Layer 6: PSSP driver, PVS Stage 1, draw checks \& PV stack
    │
    ├── books/                      <-- Probing \& Database Storage Subsystem
    │   ├── opening\_book.h          <-- Reader interface for octo\_book.bin (mmap \& temperature scaling)
    │   ├── opening\_book.c          <-- mmap handling, trie node probing, \& selection math
    │   ├── tablebase.h             <-- Syzygy / Endgame tablebase probing interface
    │   └── tablebase.c             <-- Endgame WDL/DTZ queries \& LRU cache manager
    │
    ├── training/                   <-- Post-Compilation Ecosystem Suite
    │   ├── spsa\_tune.h             <-- SPSA search hyperparameter tuning interface
    │   ├── spsa\_tune.c             <-- SPSA stochastic parameter optimization loop
    │   ├── self\_play.h             <-- Multi-threaded selftrain \& dataset logging interface
    │   ├── self\_play.c             <-- Lazy SMP game generation \& .binpack streaming logger
    │   ├── book\_builder.h          <-- Opening book prefix trie aggregator interface
    │   └── book\_builder.c          <-- In-memory prefix trie \& octo\_book.bin serializer
    │
    └── uci/                        <-- External Interface \& Control Layer (Layer 7)
        ├── uci.h                   <-- Asynchronous stdin reader \& UCI options struct definitions
        └── uci.c                   <-- Async input reader thread, command parser, \& Stage 0 handler
```

\---

## 🛠️ Building \& Compilation

### Native Linux Build (AMD Zen 5 Optimization)

Targeting the 16-core AMD Zen 5 ("Strix Halo") workstation microarchitecture:

```bash
make clean \&\& make -j$(nproc)
```

*Compiler Flags:* Target flags include `-O3 -march=znver5 -flto -pthread`. Header inclusion paths cover `-Isrc -Isrc/octopssp -Isrc/books -Isrc/training -Isrc/uci`.

### Windows Win64 Cross-Compilation

To cross-compile standalone Win64 executables directly from Linux using the MinGW-w64 toolchain:

```bash
make win64
```

*Cross-Compiler Toolchain:* Uses `x86\_64-w64-mingw32-gcc` with `-static -lpthread`. Win32 Large Pages are handled via `VirtualAlloc(NULL, size, MEM\_RESERVE | MEM\_COMMIT | MEM\_LARGE\_PAGES, PAGE\_READWRITE)` abstractions.

\---

## 📜 Coding Conventions \& AI Guardrails

* **C Baseline:** Strict C11 baseline without C++ object-oriented overhead or template bloat.
* **Identifier Syntax:** Standardized `snake\_case` across all identifier names (types, variables, functions, constants, macros, and file names).
* **String Management:** Plain-text string literals must be avoided in core translation units and instead routed through the centralized catalog in `src/strings.h` and `src/strings.c` via `msg\_id\_t` enums.
* **AI Coding Guardrails:** Non-negotiable microarchitectural invariants (compile-time color specialization, $O(1)$ LSB dispatch, zero-arithmetic line slicing, deferred NNUE accumulators, lockless XOR TT entries) are protected by repository specifications (`AGENTS.md`), inline `// INVARIANT:` source tags, and automated CI verification gates (`-DVERIFY\_STATE` debug flag, automated `objdump -d` regression checks).

