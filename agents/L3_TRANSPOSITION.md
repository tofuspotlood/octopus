# L3_TRANSPOSITION.md — Layer 3 Architecture Specification & Interface Contract

> **Target Layer:** Layer 3 (Lockless Color-Partitioned Transposition Table Substrate & Quiescence Transposition Memory)  
> **Source Files:** `src/octopssp/include/tt.h`, `src/octopssp/tt.c`, `src/octopssp/templates/tt_tmpl.h`, `src/octopssp/include/qtt.h`, `src/octopssp/qtt.c`, `src/octopssp/templates/qtt_tmpl.h`  
> **Target Architecture:** AMD Zen 5 (`-march=znver5` / `-march=znver4`)  
> **Language Standard:** Plain C11 (`-std=c11`)  
> **Policy Enforcement:** Strict Immutability & Contract-Driven Boundary Enforcement

---

## 1. Executive Overview & Layer 3 Scope

Layer 3 provides the high-throughput, lockless transposition memory substrate for the **OctoPSSP** search kernel:

$$\text{Layer 7 (UCI)} \longrightarrow \text{Layer 6 (Search)} \longrightarrow \text{Layer 5 (Eval)} \longrightarrow \text{Layer 4 (Moves)} \longrightarrow \mathbf{\text{Layer 3 (TT \& QTT)}} \longrightarrow \text{Layer 2 (Bitboards)} \longrightarrow \text{Layer 1 (Datatypes)}$$

Layer 3 manages two distinct categories of color-partitioned transposition memory:
1. **Mainline Transposition Tables (`tt_white` / `tt_black`)**: Stores search depth, static evaluations, minimax scores, bound types, and best moves for deep mainline search nodes ($d \ge 1$).
2. **Quiescence Transposition Tables (`qtt_white` / `qtt_black`)**: Stores tactical evaluation bounds and move cutoffs for tactical quiescence search nodes ($d \le 0$).

Layer 3 operates strictly top-down: it depends ONLY on Layer 2 (`bitboards.h`), Layer 1 (`types.h`), and `macro_utils.h`. Upward header inclusions to Layer 4 (`moves.h`), Layer 5 (`eval.h`), or Layer 6 (`search.h`) are **STRICTLY FORBIDDEN**.

---

## 2. Physical Color Segregation & Perspective-Split Architecture

To eliminate runtime branch predictor churn and lock contention across SMP threads, Layer 3 enforces complete physical segregation of memory pools by player color.

### 2.1 Color-Partitioned Pool Pairs

Mainline and Quiescence hash pools are allocated as dual independent arrays:
* `tt_white` and `tt_black` for mainline search.
* `qtt_white` and `qtt_black` for quiescence search.

```c
/* Global Pool Pointer Declarations (tt.h & qtt.h) */
extern tt_bucket_t  *tt_white;
extern tt_bucket_t  *tt_black;
extern size_t        tt_num_buckets;
extern uint64_t      tt_mask;
extern uint8_t       tt_generation;

extern qtt_bucket_t *qtt_white;
extern qtt_bucket_t *qtt_black;
extern size_t        qtt_num_buckets;
extern uint64_t      qtt_mask;
extern uint8_t       qtt_generation;
```

### 2.2 Zero Side-to-Move Payload Bits Invariant
Because table selection is implicitly resolved at compile time by perspective-split search callers (`mtd_search_white` probes `tt_white` via `octopssp_tt_probe_white`), **storing side-to-move bits or modifying Zobrist keys with side-to-move toggles is strictly PROHIBITED**. 

Color is implicitly encoded by selecting the color-segregated memory pool, saving payload bitwidth and simplifying hash key calculations across all 792 Zobrist keys.

---

## 3. Lockless 16-Byte XOR Entry & 64-Byte Bucket Layout

Layer 3 structures are designed for maximum hardware L1 data cache alignment (`alignas(64)`), eliminating cache-line split penalties and supporting lockless 16-byte atomic reads/writes.

### 3.1 16-Byte Transposition Entry Layout (`tt_entry_t` / `qtt_entry_t`)

```c
typedef struct {
    uint64_t key_xor_data; /* zobrist_key ^ payload_64 */
    uint64_t payload_64;   /* Bit-packed 64-bit payload */
} tt_entry_t;

typedef struct {
    uint64_t key_xor_data; /* zobrist_key ^ payload_64 */
    uint64_t payload_64;   /* Bit-packed 64-bit payload */
} qtt_entry_t;
```

### 3.2 64-Byte Aligned 4-Slot Bucket (`tt_bucket_t` / `qtt_bucket_t`)

Each hash bucket contains exactly 4 associative entry slots, aligned to 64 bytes (`alignas(64)`). This guarantees that probing any hash bucket fetches all 4 associative slots in a single L1 data cache line read.

```c
#define TT_BUCKET_SIZE 4
#define QTT_BUCKET_SIZE 4

typedef struct {
    alignas(64) tt_entry_t slots[TT_BUCKET_SIZE];
} tt_bucket_t;

typedef struct {
    alignas(64) qtt_entry_t slots[QTT_BUCKET_SIZE];
} qtt_bucket_t;
```

### 3.3 64-Bit Payload Bit-Packing Specification

The 64-bit payload (`payload_64`) packs 6 distinct search attributes into a single 8-byte scalar:

$$\begin{array}{|c|c|c|c|c|c|}
\hline
\text{generation (6b)} & \text{bound (2b)} & \text{depth (8b)} & \text{static\_eval (16b)} & \text{score (16b)} & \text{move (16b)} \\
\text{Bits 58..63} & \text{Bits 56..57} & \text{Bits 48..55} & \text{Bits 32..47} & \text{Bits 16..31} & \text{Bits 0..15} \\
\hline
\end{array}$$

```c
/* Payload Packing Inline Function (tt.h) */
static inline uint64_t octopssp_tt_pack_payload(uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    return ((uint64_t)(uint16_t)move) |
           (((uint64_t)(uint16_t)score) << 16) |
           (((uint64_t)(uint16_t)static_eval) << 32) |
           (((uint64_t)(uint8_t)depth) << 48) |
           (((uint64_t)(bound & 0x3)) << 56) |
           (((uint64_t)(gen & 0x3F)) << 58);
}

/* Payload Unpacking Inline Function (tt.h) */
static inline void octopssp_tt_unpack_payload(uint64_t payload, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound) {
    *move        = (uint16_t)(payload & 0xFFFFULL);
    *score       = (int16_t)(uint16_t)((payload >> 16) & 0xFFFFULL);
    *static_eval = (int16_t)(uint16_t)((payload >> 32) & 0xFFFFULL);
    *depth       = (int8_t)(uint8_t)((payload >> 48) & 0xFFULL);
    *bound       = (uint8_t)((payload >> 56) & 0x3ULL);
}
```

---

## 4. Lockless XOR Integrity Probe & Age-Decay Replacement Engines

Layer 3 uses **XOR verification** (`key_xor_data == zobrist_key ^ payload_64`) to guarantee lockless data integrity across multi-threaded operations without requiring mutexes or spinlocks.

### 4.1 Generic Inlined Probe Routine

```c
static inline bool octopssp_tt_probe_generic(const tt_bucket_t *tt, uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen) {
    if (!tt || tt_num_buckets == 0) return false;

    size_t index = zobrist_key & tt_mask;
    const tt_bucket_t *bucket = &tt[index];

    for (int i = 0; i < TT_BUCKET_SIZE; i++) {
        uint64_t k_xor = bucket->slots[i].key_xor_data;
        uint64_t p_load = bucket->slots[i].payload_64;

        /* Lockless XOR Verification */
        if ((k_xor ^ p_load) == zobrist_key) {
            octopssp_tt_unpack_payload(p_load, move, score, static_eval, depth, bound);

            uint8_t entry_gen = (uint8_t)((p_load >> 58) & 0x3FULL);
            uint8_t gen_diff = (uint8_t)(gen - entry_gen);

            if (gen_diff < 64) {
                return true;
            }
        }
    }
    return false;
}
```

### 4.2 Generic Inlined Write Routine & Age-Decay Replacement

When inserting a new entry into a 4-slot bucket, Layer 3 evaluates the **Age-Decay Replacement Formula**:

$$\text{Replacement Score} = \text{entry\_depth} - 6 \times (\text{current\_generation} - \text{entry\_generation})$$

If a slot's Zobrist key matches the incoming key, the slot is overwritten in-place. Otherwise, the slot with the lowest replacement score is evicted.

```c
static inline void octopssp_tt_write_generic(tt_bucket_t *tt, uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    if (!tt || tt_num_buckets == 0) return;

    size_t index = zobrist_key & tt_mask;
    tt_bucket_t *bucket = &tt[index];

    int replace_slot = 0;
    int lowest_replace_score = 0x7FFFFFFF;

    uint64_t new_payload = octopssp_tt_pack_payload(move, score, static_eval, depth, bound, gen);

    for (int i = 0; i < TT_BUCKET_SIZE; i++) {
        uint64_t k_xor = bucket->slots[i].key_xor_data;
        uint64_t p_load = bucket->slots[i].payload_64;

        /* Overwrite matching Zobrist key in-place */
        if ((k_xor ^ p_load) == zobrist_key) {
            replace_slot = i;
            break;
        }

        /* Age-decay replacement evaluation */
        int entry_depth = (int8_t)(uint8_t)((p_load >> 48) & 0xFFULL);
        uint8_t entry_gen = (uint8_t)((p_load >> 58) & 0x3FULL);
        uint8_t gen_diff = (uint8_t)(gen - entry_gen);

        int r_score = entry_depth - 6 * (int)gen_diff;
        if (r_score < lowest_replace_score) {
            lowest_replace_score = r_score;
            replace_slot = i;
        }
    }

    tt_entry_t *entry = &bucket->slots[replace_slot];
    entry->payload_64 = new_payload;
    entry->key_xor_data = zobrist_key ^ new_payload;
}
```

---

## 5. Mainline TT vs. Quiescence QTT Inter-Table Seeding Protocol

Layer 3 maintains strict functional separation between mainline search memory (`TT`) and quiescence search memory (`QTT`):

1. **Mainline Writes ($d \ge 1$)**: Mainline search nodes MUST write strictly to `tt_white` or `tt_black`.
2. **Quiescence Writes ($d \le 0$)**: Tactical quiescence search nodes MUST write strictly to `qtt_white` or `qtt_black`.
3. **Safe Inter-Table QTT Seeding**: When mainline search ($d \ge 1$) probes `TT` and experiences a lookup miss, it MAY probe `QTT` **strictly to extract `tt_move` for seeding MovePicker Stage 1**. Mainline search MUST discard the QTT score and depth bounds, as quiescence scores lack full mainline horizon verification.

---

## 6. Lifecycle & Memory Management API (`octopssp_tt_*` / `octopssp_qtt_*`)

Layer 3 provides allocation, clearing, and deallocation routines. Bucket counts are strictly rounded down to the nearest power of two to allow bitwise masking (`index = zobrist_key & mask`).

```c
/* Mainline Transposition Table Lifecycle API (tt.h / tt.c) */
void octopssp_tt_init(size_t size_mb);
void octopssp_tt_free(void);
void octopssp_tt_clear(void);

/* Quiescence Transposition Table Lifecycle API (qtt.h / qtt.c) */
void octopssp_qtt_init(size_t size_mb);
void octopssp_qtt_free(void);
void octopssp_qtt_clear(void);
```

### 6.1 Dual-Pool Memory Sizing Contract
When `octopssp_tt_init(size_mb)` or `octopssp_qtt_init(size_mb)` is called, the total memory `size_mb` is split equally between White and Black pools:
$$\text{Pool Size per Color} = \frac{\text{size\_mb}}{2}$$

If `size_mb = 128`, 64 MB is allocated to `tt_white` ($1{,}048{,}576$ buckets, $4{,}194{,}304$ slots) and 64 MB is allocated to `tt_black`.

---

## 7. Caller Pre-Conditions & Layer Boundary Enforcement

1. **Header Inclusion Flatness**: Callers MUST include Layer 3 headers via flat inclusion paths (`#include "tt.h"`, `#include "qtt.h"`).
2. **Upward Include Prohibition**: `tt.h` and `qtt.h` MUST NOT include Layer 4 (`moves.h`), Layer 5 (`eval.h`), or Layer 6 (`search.h`).
3. **Lockless Threading Invariant**: Pointers returned by `octopssp_tt_probe` or modified by `octopssp_tt_write` are thread-safe under lockless 16-byte atomic memory rules.
4. **Generation Increment**: UCI driver or search controllers MUST increment `tt_generation` and `qtt_generation` (`generation = (generation + 1) & 0x3F`) at the start of each new search root iteration.

---

## 8. Immutability & Architectural Reassessment Policy

As codified in `AGENTS.md`:
* Layer 3 source and header files (`tt.h`, `tt.c`, `tt_tmpl.h`, `qtt.h`, `qtt.c`, `qtt_tmpl.h`) are **FROZEN**.
* Direct modifications to Layer 3 memory layouts, replacement formulas, or bucket alignments are strictly PROHIBITED without an approved **Architectural Reassessment Proposal** audited against 64-byte L1 cache line alignment, 16-byte XOR lockless integrity, and zero side-to-move key invariants.
