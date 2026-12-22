# Layer 5 (Evaluation Subsystem & HalfKA NNUE) Agent Guardrails & Architectural Directives

## Executive Overview
This document defines the binding architectural invariants, memory layout contracts, and SIMD vector execution directives for Layer 5 (Evaluation Pipeline) of the OctoPSSP search kernel and Octopus ecosystem. All human developers and AI coding agents working on `src/octopssp/include/eval.h`, `src/octopssp/eval.c`, and related offline diagnostic/tuning utilities MUST follow these guardrails strictly without exception.

---

## 1. Core Layer 5 Architectural Invariants

### Lower-Layer Immutability & One-Way Dependency Rule
* **Layers 1–4 Strict Freeze**: Layers 1–4 (`types.h`, `bitboards.*`, `tt.*`, `qtt.*`, `movegens.*`, `moves.*`, `makemove_tmpl.h`) are strictly FROZEN.
* **Zero Modification of Lower Layers**: Layer 5 implementation code MUST NOT add parameters, struct fields, or conditional checks into lower-layer header or source files.
* **Include Path Flatness**: All headers MUST be included using flat filenames without directory paths (e.g., `#include "eval.h"`, `#include "types.h"`, `#include "chess.h"`, `#include "strings.h"`).

### Domain Separation & Pure State Observation
* **Read-Only Board State**: `octopssp_eval_position` and all evaluation routines strictly observe board state via `const board_t* brd`.
* **StateInfo Dirty Log Reading**: Incremental accumulator updates read mutation history strictly from `st->dirty_log` (`dirty_num`, `piece`, `from_sq`, `to_sq`).
* **Zero Legality or Search Logic in Layer 5**: Layer 5 is restricted strictly to feature extraction, accumulator reconciliation, SIMD forward inference, and step quantization.

---

## 2. Test Execution & Diagnostic Scaffolding Boundary (Build-Time vs. Runtime)

### Build-Time Invariant Verification (Static Test Suites)
* **Zero Runtime Overhead for Proven Invariants**: Structural invariants, static feature mappings, weight alignment invariants (64-byte boundary verification), and precomputed tables that are fully validated during build-time compilation or by static unit test suites (`make test`, `test_bitboards`, `test_eval`) MUST NOT be re-tested defensively inside production runtime routines or hot-path search loops.
* **Test Suite Scope**: Static test suites are dedicated exclusively to offline regression testing, formal mathematical verification, and build-time invariant validation. Static test runners MUST NOT host runtime state monitoring hooks or CLI interactive diagnostic logic.

### Runtime Self-Tests & Operational Diagnostics (`octopus` Binary)
* **Runtime Diagnostic Isolation**: Interactive CLI diagnostics, live state monitoring, runtime accumulator three-point parity checks (`octopssp_eval_verify_accumulator`), and stateful invariant assertions (e.g., `-DVERIFY_STATE`, `--eval-diag`) belong strictly inside the `octopus` runtime binary.
* **Zero Path Contamination**: Diagnostic logging, state dumpers, and runtime verification routines MUST be gated behind explicit build flags (`#ifdef VERIFY_STATE`) or CLI flags (`--eval-diag`). When these flags are disabled, production evaluation execution paths MUST compile to pure, unencumbered AVX-512 SIMD vector streaming with zero branch overhead.

---

## 3. HalfKA NNUE Topology & Quantized Activation Contract

### Topology & Feature Space
* **Feature Space**: 768 x K_buckets sparse binary inputs encoding friendly and enemy piece placements relative to the side-to-move's king bucket (`K_buckets = 8`), applying horizontal king-side mirroring to halve feature table footprint.
* **Dual-Perspective Accumulator Structure**:
  ```c
  typedef struct {
      alignas(64) int16_t accumulation[2][EVAL_ACCUMULATOR_SIZE];
      bool computed[2];
  } eval_accumulator_t;
  ```
* **64-Byte Cache-Line Alignment**: `eval_accumulator_t` structures and weight arrays MUST be strictly 64-byte aligned (`alignas(64)`) for AVX-512 / AVX2 SIMD vector streaming.
* **Network Execution Stack**:
  `(768 x 8 -> 256) x 2 -> Layer 1 (512 -> 32) -> Layer 2 (32 -> 1)`

### Activation Function & Vector Math
* **Squared Clipped ReLU**: `clamp(x, 0, 127)^2`.
* **AVX-512 Integer Vectorization**: Forward inference through dense layers MUST use vectorized 512-bit integer dot products (`_mm512_dpbusd_epi32` or `_mm256_maddubs_epi16`) to complete full leaf node evaluation in under 25 nanoseconds.

### Evaluation Step Quantization
* **MTD(f) Zero-Window Thrashing Mitigation**: Raw centipawn network output MUST be step-quantized using bitwise masking:
  ```c
  int16_t quantized_score = raw_score & ~0x03;
  ```
* **Score Granularity Protection**: Step quantization dampens micro-granularity fluctuations, preventing zero-window search oscillation and TT eviction thrashing during MTD(f) convergence passes.

---

## 4. Deferred Accumulator Reconciliation Protocol

### Zero Cycles Paid on Cutoffs
* **Traversals Paid in Zero SIMD Cycles**: During tree traversal in Stages 1–3, `make_move` executes no SIMD vector additions or feature transformations. It merely appends up to 3 modified piece tuples into `st->dirty_log`.
* **Stage 4 Deferred Evaluation**: Accumulator reconciliation occurs lazily and exclusively when `octopssp_eval_position` is invoked at Stage 4 leaf nodes (`depth <= 0`).

### Reconciliation Fallback Algorithm
1. **Clean Accumulator Check**: If `acc->computed[perspective]` is true, proceed directly to forward inference.
2. **Stack Walk (Same King Bucket)**: If the active king remains in the same king bucket as an ancestor frame, walk backward up the `state_info_t` stack to the nearest clean accumulator and apply incremental SIMD vector updates:
   $$\text{Accumulator}_{\text{new}} = \text{Accumulator}_{\text{old}} + \sum \text{Weights}_{\text{added}} - \sum \text{Weights}_{\text{removed}}$$
3. **FinnyTable / Direct Refresh (King Bucket Changed)**: If the active king moved across bucket boundaries, retrieve the precomputed king-bucket baseline from the FinnyTable cache or execute a full 64-byte vector refresh from scratch.

---

## 5. String Management & Diagnostic Integrity

### String Catalog Enforcement
* Plain-text string literals MUST NOT be embedded directly in engine evaluation execution routines.
* Diagnostic logs, dataset ingestion summaries, and error reports MUST be dispatched through `strings_print_msg()` and `strings_print_msg_fmt()` using the indexed `msg_id_t` catalog defined in `src/strings.h`.

### Parity Verification Gate (`octopssp_eval_verify_accumulator`)
* Layer 5 self-diagnostics (`--eval-diag`) MUST continuously verify three-point parity:
  $$\text{Incremental Accumulator Update} \equiv \text{Full Scratch Accumulator Refresh}$$
* Any desynchronization between incremental `st->dirty_log` replay and full feature recomputation MUST immediately trigger an assertion failure in diagnostic mode.
