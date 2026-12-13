# Layer 3 Agent Guardrails: Segregated Transposition Memory (src/octopssp/tt.* & qtt.*)

## 1. Architectural Role & Module Boundaries
Layer 3 defines the lockless, color-partitioned Transposition Table (TT) and Quiescent Transposition Table (QTT) memory substrate for the OctoPSSP search kernel. 
Dependencies flow strictly top-down: Layer 3 depends ONLY on Layer 2 (`bitboards.h`) and Layer 1 (`types.h`). Upward includes (to Layer 4 `moves.h` or Layer 6 `search.h`) are strictly FORBIDDEN.

---

## 2. Non-Negotiable Invariants (DO NOT REFACTOR)

### INVARIANT 1: Physical Color Segregation
- Mainline search memory (depth d >= 1) MUST be physically split into two independent memory pools: `tt_white` and `tt_black`.
- Quiescence search memory (depth d <= 0) MUST be physically split into two independent memory pools: `qtt_white` and `qtt_black`.
- FORBIDDEN: Combining White and Black entries into a single unified global hash table.
- Rationale: Working set isolation prevents high-frequency tactical churn on one side from evicting stable PV bounds for the opponent, and eliminates cross-ply CPU L1/L2/L3 cache-line false sharing during Lazy SMP traversal.

### INVARIANT 2: Zero Side-to-Move Payload Bits
- Table selection is implicitly resolved by the specialized search caller (`mtd_search_white` probes `tt_white`).
- FORBIDDEN: Storing a side-to-move bit or toggling side-to-move Zobrist keys in entry payloads.

### INVARIANT 3: Lockless 16-Byte XOR Entry Verification
- Entries MUST use 16-byte aligned structures (`tt_entry_t`).
- Buckets MUST contain exactly 4 associative entry slots, cache-line aligned to 64 bytes (`alignas(64)`), typed as `tt_bucket_t`.
- Integrity verification MUST use XOR encoding: `key_xor_data == zobrist_key ^ payload_64`.
- FORBIDDEN: Adding `pthread_mutex_t`, `std::mutex`, or atomic locking primitives to hash table probe/write loops.

### INVARIANT 4: Age-Decay Replacement Formula
- Replacement target selection within a 4-entry bucket MUST evaluate:
  `Replacement Score = depth - 6 * (current_generation - entry_generation)`

### INVARIANT 5: Safe Inter-Table QTT Seeding
- Stage 4 quiescence search writes are restricted to `qtt_white` and `qtt_black`.
- Mainline search (d >= 1) probing `tt_white`/`tt_black` may probe `qtt_white`/`qtt_black` on a miss STRICTLY to extract `tt_move` for MovePicker Stage 1 seeding. Mainline search MUST ignore QTT score and depth bounds.

---

## 3. Mandatory Struct & Bit-Packing Layouts

### A. Main Transposition Table Entry Layout (16 Bytes)
```c
typedef struct {
    uint64_t key_xor_data; /* zobrist_key ^ payload_64 */
    uint64_t payload_64;   /* Packed payload fields */
} tt_entry_t;

typedef struct {
    tt_entry_t slots[4];
} alignas(64) tt_bucket_t;
```

### B. Payload Bit-Packing Spec (64 Bits Total)
- `move`        : Bits 0..15  (16 bits) -> Pack from_sq (6b), to_sq (6b), flags (4b)
- `score`       : Bits 16..31 (16 bits) -> Signed int16_t evaluation / mate score
- `static_eval` : Bits 32..47 (16 bits) -> Signed int16_t static evaluation
- `depth`       : Bits 48..55 (8 bits)  -> Signed int8_t search depth
- `bound_type`  : Bits 56..57 (2 bits)  -> 0=NONE, 1=UPPER (Fail-Low), 2=LOWER (Fail-High), 3=EXACT
- `generation`  : Bits 58..63 (6 bits)  -> Root search generation counter (0..63)

---

## 4. Required C11 Function Signatures

### Memory Allocation & Lifecycle (`tt.c` & `qtt.c`)
```c
void octopssp_tt_init(size_t size_mb);
void octopssp_tt_free(void);
void octopssp_tt_clear(void);

void octopssp_qtt_init(size_t size_mb);
void octopssp_qtt_free(void);
void octopssp_qtt_clear(void);
```

### Color-Specialized Probes & Writes
```c
/* Main TT Interface */
bool octopssp_tt_probe_white(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_tt_write_white(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);

bool octopssp_tt_probe_black(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_tt_write_black(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);

/* Quiescent TT Interface */
bool octopssp_qtt_probe_white(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_qtt_write_white(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);

bool octopssp_qtt_probe_black(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_qtt_write_black(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);
```

