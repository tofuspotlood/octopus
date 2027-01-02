# Layer 5 (Evaluation Subsystem & HalfKAv2_hm NNUE) Agent Guardrails & Architectural Directives

## Executive Overview
This document defines the binding architectural invariants, memory layout contracts, component boundaries, and SIMD vector execution directives for Layer 5 (Evaluation Pipeline) of the OctoPSSP search kernel and Octopus ecosystem. Following the refactoring mandate, Layer 5 has transitioned from legacy HalfKA to **HalfKAv2_hm** (HalfKAv2 with horizontal king-side mirroring) and has been modularized into two distinct architectural sub-layers: **Layer 5a (NNUE Substrate)** and **Layer 5b (Evaluation Wrappers & Hooks)**. All human developers and AI coding agents working on `src/octopssp/include/nnue.h`, `src/octopssp/nnue.c`, `src/octopssp/include/eval.h`, `src/octopssp/eval.c`, `src/octopssp/templates/eval_tmpl.h`, `src/tests/test_nnue.c`, `src/tests/test_eval.c`, and related offline diagnostic/tuning utilities MUST follow these guardrails strictly without exception.

---

## 1. Core Layer 5 Architectural Invariants & Sub-Layer Partition

### Lower-Layer Immutability & One-Way Dependency Rule
* **Layers 1–4 Strict Freeze**: Layers 1–4 (`types.h`, `bitboards.*`, `tt.*`, `qtt.*`, `movegens.*`, `moves.*`, `makemove_tmpl.h`) are strictly FROZEN.
* **Zero Modification of Lower Layers**: Layer 5 implementation code MUST NOT add parameters, struct fields, or conditional checks into lower-layer header or source files.
* **Include Path Flatness**: All headers MUST be included using flat filenames without directory paths (e.g., `#include "eval.h"`, `#include "nnue.h"`, `#include "types.h"`, `#include "chess.h"`, `#include "macro_utils.h"`).

### Layer 5a / Layer 5b Architectural Sub-Layer Decomposition
Layer 5 is partitioned into two specialized, modular sub-layers to enforce strict domain separation between neural network substrate computations and search evaluation interfaces:

* **Layer 5a — HalfKAv2_hm NNUE Substrate (`nnue.h`, `nnue.c`, `test_nnue.c`)**:
  - **Responsibilities**: Low-level neural network feature extraction, 32-bucket factorizer spatial lookup table (`halfkav2_factorizer_table`, `HALFKA_V2_ORIENTED_INDEX`), 64-byte aligned dual-perspective accumulators (`nnue_accumulator_t`), network weight topologies (`HalfKAv2_NNUEWeights`, `g_nnue_weights`), AVX-512 forward vector inference, accumulator refresh/update/verification (`octopssp_nnue_refresh_accumulator`, `octopssp_nnue_update_accumulator`, `octopssp_nnue_verify_accumulator`), FEN/binpack dataset ingestion (`octopssp_nnue_load_dataset_fen`, `octopssp_nnue_load_binpack`), and substrate diagnostics (`nnue_diag_stats_t`).
  - **Isolation Contract**: Layer 5a is completely self-contained and operates independently of search evaluation wrappers. It MUST NOT include `eval.h` or depend on Layer 5b dispatch routines.
  - **Dedicated Test Runner**: `test_nnue.c` (`bin/test_nnue`).

* **Layer 5b — Evaluation Function Wrappers & Hooks (`eval.h`, `eval.c`, `eval_tmpl.h`, `test_eval.c`)**:
  - **Responsibilities**: High-level position evaluation hooks and dispatch wrappers consumed by Layer 6 search kernels (`octopssp_eval_init`, `octopssp_eval_position_white`, `octopssp_eval_position_black`, `octopssp_eval_position_side`, `octopssp_eval_position`), compile-time perspective-split template expansion (`eval_tmpl.h`), material/position differential sensitivity validation, and integration with MTD(f) step quantization.
  - **Dependency Contract**: Layer 5b depends strictly downward on Layer 5a (`#include "nnue.h"`).
  - **Dedicated Test Runner**: `test_eval.c` (`bin/test_eval`).

### Domain Separation & Pure State Observation
* **Read-Only Board State**: `octopssp_eval_position` and all evaluation routines strictly observe board state via `const board_t* brd`.
* **StateInfo Dirty Log Reading**: Incremental accumulator updates read mutation history strictly from `st->dirty_log` (`dirty_num`, `piece`, `from_sq`, `to_sq`).
* **Zero Legality or Search Logic in Layer 5**: Layer 5 is restricted strictly to feature extraction, accumulator reconciliation, SIMD forward inference, and step quantization.

---

## 2. HalfKAv2_hm NNUE Topology & Quantized Activation Contract

### Factorizer Lookup Table & Oriented Index Macro
```c
#define NNUE_K_BUCKETS 32

/* HalfKAv2_hm Factorizer Index Lookup Macro */
#define HALFKA_V2_ORIENTED_INDEX(sq, piece, king_sq) \
    (halfkav2_factorizer_table[(king_sq)][(piece)][(sq)])
```

### Weight Array & Accumulator Memory Layout
* **Dual-Perspective Accumulator Structure**:
```c
typedef struct {
    alignas(64) int16_t accumulation[2][NNUE_ACCUMULATOR_SIZE];
    bool computed[2];
} nnue_accumulator_t;
```
* **HalfKAv2_NNUEWeights Specification**:
```c
typedef struct {
    /* 24,576 Features x 256 Accumulator Channels = 6,291,456 int16_t (12.58 MB) */
    alignas(64) int16_t ft_weights[NNUE_FEATURE_SIZE * NNUE_ACCUMULATOR_SIZE];
    alignas(64) int16_t ft_biases[NNUE_ACCUMULATOR_SIZE];

    /* Layer 1: 512 inputs (2x256 accumulators) -> 32 hidden units */
    alignas(64) int8_t  l1_weights[512 * NNUE_L1_SIZE];
    alignas(64) int32_t l1_biases[NNUE_L1_SIZE];

    /* Layer 2: 32 hidden units -> 1 scalar evaluation score */
    alignas(64) int8_t  l2_weights[NNUE_L1_SIZE];
    int32_t             l2_bias;
} HalfKAv2_NNUEWeights;
```

### Symmetric Evaluation Step Quantization
```c
int32_t abs_score = (raw_score < 0) ? -raw_score : raw_score;
int16_t quantized_abs = saturate_to_int16(abs_score >> 4) & ~0x03;
int16_t final_score = (raw_score < 0) ? -quantized_abs : quantized_abs;
```
