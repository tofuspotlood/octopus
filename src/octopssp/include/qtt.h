/* =========================================================================
 * src/octopssp/qtt.h - Quiescent Transposition Table Header
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPSSP_QTT_H
#define OCTOPSSP_QTT_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdalign.h>

#include "macro_utils.h"
#include "types.h"

#define QTT_BUCKET_SIZE 4

typedef struct {
    uint64_t key_xor_data; /* zobrist_key ^ payload_64 */
    uint64_t payload_64;   /* Packed payload fields */
} qtt_entry_t;

typedef struct alignas(64) {
    qtt_entry_t slots[QTT_BUCKET_SIZE];
} qtt_bucket_t;

extern qtt_bucket_t *qtt_white;
extern qtt_bucket_t *qtt_black;
extern size_t qtt_num_buckets;
extern uint64_t qtt_mask;
extern uint8_t qtt_generation;

/* Memory Allocation & Lifecycle Interface */
void octopssp_qtt_init(size_t size_mb);
void octopssp_qtt_free(void);
void octopssp_qtt_clear(void);

/* Inline Bit-Packing Helpers */
static inline uint64_t octopssp_qtt_pack_payload(uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    return ((uint64_t)(uint16_t)move) |
           (((uint64_t)(uint16_t)score) << 16) |
           (((uint64_t)(uint16_t)static_eval) << 32) |
           (((uint64_t)(uint8_t)depth) << 48) |
           (((uint64_t)(bound & 0x3)) << 56) |
           (((uint64_t)(gen & 0x3F)) << 58);
}

static inline void octopssp_qtt_unpack_payload(uint64_t payload, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound) {
    *move        = (uint16_t)(payload & 0xFFFFULL);
    *score       = (int16_t)(uint16_t)((payload >> 16) & 0xFFFFULL);
    *static_eval = (int16_t)(uint16_t)((payload >> 32) & 0xFFFFULL);
    *depth       = (int8_t)(uint8_t)((payload >> 48) & 0xFFULL);
    *bound       = (uint8_t)((payload >> 56) & 0x3ULL);
}

/* Core Inlined Probe Engine */
static inline bool octopssp_qtt_probe_generic(const qtt_bucket_t *qtt, uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen) {
    if (!qtt || qtt_num_buckets == 0) return false;

    size_t index = zobrist_key & qtt_mask;
    const qtt_bucket_t *bucket = &qtt[index];

    for (int i = 0; i < QTT_BUCKET_SIZE; i++) {
        uint64_t k_xor = bucket->slots[i].key_xor_data;
        uint64_t p_load = bucket->slots[i].payload_64;

        /* Lockless XOR Integrity Verification */
        if ((k_xor ^ p_load) == zobrist_key) {
            octopssp_qtt_unpack_payload(p_load, move, score, static_eval, depth, bound);

            uint8_t entry_gen = (uint8_t)((p_load >> 58) & 0x3FULL);
            uint8_t gen_diff = (uint8_t)(gen - entry_gen);

            if (gen_diff < 64) {
                return true;
            }
        }
    }
    return false;
}

/* Core Inlined Write Engine */
static inline void octopssp_qtt_write_generic(qtt_bucket_t *qtt, uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    if (!qtt || qtt_num_buckets == 0) return;

    size_t index = zobrist_key & qtt_mask;
    qtt_bucket_t *bucket = &qtt[index];

    int replace_slot = 0;
    int lowest_replace_score = 0x7FFFFFFF;

    uint64_t new_payload = octopssp_qtt_pack_payload(move, score, static_eval, depth, bound, gen);

    for (int i = 0; i < QTT_BUCKET_SIZE; i++) {
        uint64_t k_xor = bucket->slots[i].key_xor_data;
        uint64_t p_load = bucket->slots[i].payload_64;

        /* Overwrite matching Zobrist key in-place */
        if ((k_xor ^ p_load) == zobrist_key) {
            replace_slot = i;
            break;
        }

        /* Age-decay replacement formula: depth - 6 * (gen - entry_gen) */
        int entry_depth = (int8_t)(uint8_t)((p_load >> 48) & 0xFFULL);
        uint8_t entry_gen = (uint8_t)((p_load >> 58) & 0x3FULL);
        uint8_t gen_diff = (uint8_t)(gen - entry_gen);

        int r_score = entry_depth - 6 * (int)gen_diff;
        if (r_score < lowest_replace_score) {
            lowest_replace_score = r_score;
            replace_slot = i;
        }
    }

    qtt_entry_t *entry = &bucket->slots[replace_slot];
    entry->payload_64 = new_payload;
    entry->key_xor_data = zobrist_key ^ new_payload;
}

/* ========================================================================= */
/* PERSPECTIVE-SPLIT MACRO DSL EXPANSION                                    */
/* ========================================================================= */

/* 1. Compile White Specialization */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black
#include "qtt_impl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

/* 2. Compile Black Specialization */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white
#include "qtt_impl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

#endif /* OCTOPSSP_QTT_H */
