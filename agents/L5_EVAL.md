# Layer 5 (Evaluation Subsystem & HalfKAv2_hm NNUE) Agent Guardrails & Architectural Directives

## Executive Overview
This document defines the binding architectural invariants, memory layout contracts, and SIMD vector execution directives for Layer 5 (Evaluation Pipeline) of the OctoPSSP search kernel and Octopus ecosystem. Following the refactoring mandate, Layer 5 has transitioned from legacy HalfKA to **HalfKAv2_hm** (HalfKAv2 with horizontal king-side mirroring). All human developers and AI coding agents working on `src/octopssp/include/eval.h`, `src/octopssp/eval.c`, and related offline diagnostic/tuning utilities MUST follow these guardrails strictly without exception.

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
* **Zero Runtime Overhead for Proven Invariants**: Structural invariants, static feature mappings, weight alignment invariants (64-byte boundary verification), and precomputed tables (`halfkav2_factorizer_table`) that are fully validated during build-time compilation or by static unit test suites (`make test`, `test_bitboards`, `test_eval`) MUST NOT be re-tested defensively inside production runtime routines or hot-path search loops.
* **Test Suite Scope**: Static test suites are dedicated exclusively to offline regression testing, formal mathematical verification, and build-time invariant validation. Static test runners MUST NOT host runtime state monitoring hooks or CLI interactive diagnostic logic.

### Runtime Self-Tests & Operational Diagnostics (`octopus` Binary)
* **Runtime Diagnostic Isolation**: Interactive CLI diagnostics, live state monitoring, runtime accumulator three-point parity checks (`octopssp_eval_verify_accumulator`), and stateful invariant assertions (e.g., `-DVERIFY_STATE`, `--eval-diag`) belong strictly inside the `octopus` runtime binary.
* **Zero Path Contamination**: Diagnostic logging, state dumpers, and runtime verification routines MUST be gated behind explicit build flags (`#ifdef VERIFY_STATE`) or CLI flags (`--eval-diag`). When these flags are disabled, production evaluation execution paths MUST compile to pure, unencumbered AVX-512 SIMD vector streaming with zero branch overhead.

---

## 3. HalfKAv2_hm NNUE Topology & Quantized Activation Contract

### Architectural Transition: HalfKA vs. HalfKAv2_hm
* **Elimination of Central File Asymmetries**: Standard HalfKA ($768 \times K_{\text{buckets}}$ sparse binary inputs with $K_{\text{buckets}} = 8$) exhibits positional evaluation distortions along central files (D and E files) due to interactions between king-side mirroring and piece-threat combinations. HalfKAv2 restructures spatial factorizer indexing into 32 king buckets ($K_{\text{buckets\_v2}} = 32$) to eliminate these central file asymmetries completely.
* **Horizontal King-Side Mirroring (`_hm`)**: HalfKAv2_hm re-introduces horizontal king-side mirroring onto the refined 32-bucket factorizer indexing, doubling PyTorch/ROCm training sample efficiency while maintaining exact left-right positional symmetry and delivering an estimated +15 to +25 Elo strength gain.

### Factorizer Lookup Table & Oriented Index Macro
* **Mandatory Macro Contract**: AI agents and developers MUST calculate feature indices exclusively via the precomputed `halfkav2_factorizer_table` lookup array using `HALFKA_V2_ORIENTED_INDEX`. Reverting to legacy bit-shift operations or standard 8-bucket HalfKA indexing is strictly PROHIBITED.
```c
#define K_BUCKETS_V2 32

/* HalfKAv2_hm Factorizer Index Lookup Macro */
#define HALFKA_V2_ORIENTED_INDEX(sq, piece, king_sq) \
    (halfkav2_factorizer_table[(king_sq)][(piece)][(sq)])
```

### Weight Array & Accumulator Memory Layout
* **Dual-Perspective Accumulator Structure**:
```c
typedef struct {
    alignas(64) int16_t accumulation[2][EVAL_ACCUMULATOR_SIZE];
    bool computed[2];
} eval_accumulator_t;
```
* **HalfKAv2_NNUEWeights Specification**:
```c
typedef struct {
    /* HalfKAv2 feature weights using 32 king-bucket factorizer offsets */
    alignas(64) int16_t ft_weights[K_BUCKETS_V2];
    alignas(64) int16_t ft_biases[14];

    /* Layer 1: 512 inputs (2x256 accumulators) -> 32 hidden units */
    alignas(64) int8_t  l1_weights[512 * 32];
    alignas(64) int32_t l1_biases[15];

    /* Layer 2: 32 hidden units -> 1 scalar evaluation score */
    alignas(64) int8_t  l2_weights[15];
    int32_t             l2_bias;
} HalfKAv2_NNUEWeights;
```
* **64-Byte Cache-Line Alignment**: `eval_accumulator_t` structures and `HalfKAv2_NNUEWeights` arrays MUST be strictly 64-byte aligned (`alignas(64)`) for AVX-512 / AVX2 SIMD vector streaming.
* **Network Execution Stack**:
  `(Factorizer Table [32 Buckets] -> 256 Accumulator) x 2 -> Layer 1 (512 -> 32) -> Layer 2 (32 -> 1)`

### Activation Function & Vector Math
* **Squared Clipped ReLU**: $\text{clamp}(x, 0, 127)^2$.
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

### Reconciliation Fallback Algorithm (32 King Buckets)
1. **Clean Accumulator Check**: If `acc->computed[perspective]` is true, proceed directly to forward inference.
2. **Stack Walk (Same King Bucket)**: If the active king remains in the same king bucket ($1 \dots 32$) as an ancestor frame, walk backward up the `state_info_t` stack to the nearest clean accumulator and apply incremental SIMD vector updates:
   $$\text{Accumulator}_{\text{new}} = \text{Accumulator}_{\text{old}} + \sum \text{Weights}_{\text{added}} - \sum \text{Weights}_{\text{removed}}$$
3. **FinnyTable / Direct Refresh (King Bucket Changed)**: If the active king moved across 32-bucket factorizer boundaries, retrieve the precomputed king-bucket baseline from the FinnyTable cache or execute a full 64-byte vector refresh from scratch.

---

## 5. String Management & Diagnostic Integrity

### String Catalog Enforcement
* Plain-text string literals MUST NOT be embedded directly in engine evaluation execution routines.
* Diagnostic logs, dataset ingestion summaries, and error reports MUST be dispatched through `strings_print_msg()` and `strings_print_msg_fmt()` using the indexed `msg_id_t` catalog defined in `src/strings.h`.

### Parity Verification Gate (`octopssp_eval_verify_accumulator`)
* Layer 5 self-diagnostics (`--eval-diag`) MUST continuously verify three-point parity:
  $$\text{Incremental Accumulator Update} \equiv \text{Full Scratch Accumulator Refresh}$$
* Any desynchronization between incremental `st->dirty_log` replay and full feature recomputation MUST immediately trigger an assertion failure in diagnostic mode.
