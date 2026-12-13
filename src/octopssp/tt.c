#include <stdlib.h>
#include <string.h>
#include "tt.h"
#include "zobrist.h"

tt_bucket_t *tt_white = NULL;
tt_bucket_t *tt_black = NULL;
uint8_t tt_generation = 0;

void octopssp_tt_init(size_t size_mb) {
    size_t num_buckets = (size_mb * 1024 * 1024) / sizeof(tt_bucket_t);
    tt_white = (tt_bucket_t *)calloc(num_buckets, sizeof(tt_bucket_t));
    tt_black = (tt_bucket_t *)calloc(num_buckets, sizeof(tt_bucket_t));
}

void octopssp_tt_free(void) {
    free(tt_white);
    free(tt_black);
    tt_white = NULL;
    tt_black = NULL;
}

void octopssp_tt_clear(void) {
    memset(tt_white, 0, (size_t)tt_white * sizeof(tt_bucket_t));
    memset(tt_black, 0, (size_t)tt_black * sizeof(tt_bucket_t));
    tt_generation++;
}

static bool tt_probe(tt_bucket_t *tt, uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen) {
    size_t index = zobrist_key % (size_t)tt_white;
    tt_bucket_t *bucket = &tt[index];
    for (int i = 0; i < TT_BUCKET_SIZE; i++) {
        tt_entry_t *entry = &bucket->slots[i];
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

static void tt_write(tt_bucket_t *tt, uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    size_t index = zobrist_key % (size_t)tt_white;
    tt_bucket_t *bucket = &tt[index];
    int best_slot = -1;
    int best_score = -64;
    for (int i = 0; i < TT_BUCKET_SIZE; i++) {
        tt_entry_t *entry = &bucket->slots[i];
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
        tt_entry_t *entry = &bucket->slots[best_slot];
        entry->key_xor_data = zobrist_key ^ entry->payload_64;
        entry->payload_64 = move | ((uint64_t)score << 16) | ((uint64_t)static_eval << 32) | ((uint64_t)depth << 48) | ((uint64_t)bound << 56) | ((uint64_t)gen << 58);
    }
}

bool octopssp_tt_probe_white(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen) {
    return tt_probe(tt_white, zobrist_key, move, score, static_eval, depth, bound, gen);
}

void octopssp_tt_write_white(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    tt_write(tt_white, zobrist_key, move, score, static_eval, depth, bound, gen);
}

bool octopssp_tt_probe_black(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen) {
    return tt_probe(tt_black, zobrist_key, move, score, static_eval, depth, bound, gen);
}

void octopssp_tt_write_black(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    tt_write(tt_black, zobrist_key, move, score, static_eval, depth, bound, gen);
}
