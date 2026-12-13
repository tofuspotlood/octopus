#include <stdint.h>
#include <stdbool.h>
#include "types.h"

#define TT_BUCKET_SIZE 4
#define TT_ENTRY_SIZE 16

typedef struct {
    uint64_t key_xor_data; /* zobrist_key ^ payload_64 */
    uint64_t payload_64;   /* Packed payload fields */
} tt_entry_t;

typedef struct {
    tt_entry_t slots[TT_BUCKET_SIZE];
} tt_bucket_t;

extern tt_bucket_t *tt_white;
extern tt_bucket_t *tt_black;
extern uint8_t tt_generation;

void octopssp_tt_init(size_t size_mb);
void octopssp_tt_free(void);
void octopssp_tt_clear(void);

bool octopssp_tt_probe_white(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_tt_write_white(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);

bool octopssp_tt_probe_black(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_tt_write_black(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);

extern tt_bucket_t *tt_white;
extern tt_bucket_t *tt_black;
extern uint8_t tt_generation;

void octopssp_tt_init(size_t size_mb);
void octopssp_tt_free(void);
void octopssp_tt_clear(void);

bool octopssp_tt_probe_white(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_tt_write_white(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);

bool octopssp_tt_probe_black(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_tt_write_black(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t* static_eval, int8_t depth, uint8_t bound, uint8_t gen);
