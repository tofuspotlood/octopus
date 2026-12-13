#include <stdlib.h>
#include <string.h>
#include "qtt.h"
#include "zobrist.h"

qtt_bucket_t *qtt_white = NULL;
qtt_bucket_t *qtt_black = NULL;
uint8_t qtt_generation = 0;

void octopssp_qtt_init(size_t size_mb) {
    size_t num_buckets = (size_mb * 1024 * 1024) / sizeof(qtt_bucket_t);
    qtt_white = (qtt_bucket_t *)calloc(num_buckets, sizeof(qtt_bucket_t));
    qtt_black = (qtt_bucket_t *)calloc(num_buckets, sizeof(qtt_bucket_t));
}

void octopssp_qtt_free(void) {
    free(qtt_white);
    free(qtt_black);
    qtt_white = NULL;
    qtt_black = NULL;
}

void octopssp_qtt_clear(void) {
    memset(qtt_white, 0, (size_t)qtt_white * sizeof(qtt_bucket_t));
    memset(qtt_black, 0, (size_t)qtt_black * sizeof(qtt_bucket_t));
    qtt_generation++;
}

static bool qtt_probe(qtt_bucket_t *qtt, uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen) {
    size_t index = zobrist_key % (size_t)qtt_white;
    qtt_bucket_t *bucket = &qtt[index];
    for (int i = 0; i < QTT_BUCKET_SIZE; i++) {
        qtt_entry_t *entry = &bucket->slots[i];
        if (entry->key_xor_data == (zobrist_key ^ entry->payload_64)) {
            *move = (uint16_t)(entry->payload_64 & 0xFFFF);
            *score = (int16_t)((entry->payload_64 >> 16) & 0xFFFF);
            *static_eval = (int16_t)((entry->payload_64 >> 32) & 0xFFFF);
            *depth = (int8_t)((entry->payload_64 >> 48) & 0xFF);
            *bound = (uint8_t)((entry->payload_64 >> 56) & 0x3);
            uint8_t entry_gen = (uint8_t)((entry->payload_64 >> 58) & 0x3F);
            if (gen - entry_gen < 64) {
                return true;
            }
        }
    }
    return false;
}

static void qtt_write(qtt_bucket_t *qtt, uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    size_t index = zobrist_key % (size_t)qtt_white;
    qtt_bucket_t *bucket = &qtt[index];
    int best_slot = -1;
    int best_score = -64;
    for (int i = 0; i < QTT_BUCKET_SIZE; i++) {
        qtt_entry_t *entry = &bucket->slots[i];
        if (entry->key_xor_data == (zobrist_key ^ entry->payload_64)) {
            best_slot = i;
            break;
        }
        int entry_depth = (int8_t)((entry->payload_64 >> 48) & 0xFF);
        uint8_t entry_gen = (uint8_t)((entry->payload_64 >> 58) & 0x3F);
        int score = entry_depth - 6 * (gen - entry_gen);
        if (score > best_score) {
            best_score = score;
            best_slot = i;
        }
    }
    if (best_slot != -1) {
        qtt_entry_t *entry = &bucket->slots[best_slot];
        entry->key_xor_data = zobrist_key ^ entry->payload_64;
        entry->payload_64 = move | ((uint64_t)score << 16) | ((uint64_t)static_eval << 32) | ((uint64_t)depth << 48) | ((uint64_t)bound << 56) | ((uint64_t)gen << 58);
    }
}

bool octopssp_qtt_probe_white(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen) {
    return qtt_probe(qtt_white, zobrist_key, move, score, static_eval, depth, bound, gen);
}

void octopssp_qtt_write_white(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    qtt_write(qtt_white, zobrist_key, move, score, static_eval, depth, bound, gen);
}

bool octopssp_qtt_probe_black(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen) {
    return qtt_probe(qtt_black, zobrist_key, move, score, static_eval, depth, bound, gen);
}

void octopssp_qtt_write_black(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    qtt_write(qtt_black, zobrist_key, move, score, static_eval, depth, bound, gen);
}
