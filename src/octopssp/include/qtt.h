#include <stdint.h>
#include <stdbool.h>
#include "types.h"

#define QTT_BUCKET_SIZE 4
#define QTT_ENTRY_SIZE 16

typedef struct {
    uint64_t key_xor_data; /* zobrist_key ^ payload_64 */
    uint64_t payload_64;   /* Packed payload fields */
} qtt_entry_t;

typedef struct {
    qtt_entry_t slots[QTT_BUCKET_SIZE];
} qtt_bucket_t;

extern qtt_bucket_t *qtt_white;
extern qtt_bucket_t *qtt_black;
extern uint8_t qtt_generation;

void octopssp_qtt_init(size_t size_mb);
void octopssp_qtt_free(void);
void octopssp_qtt_clear(void);

bool octopssp_qtt_probe_white(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_qtt_write_white(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);

bool octopssp_qtt_probe_black(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_qtt_write_black(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);

extern qtt_bucket_t *qtt_white;
extern qtt_bucket_t *qtt_black;
extern uint8_t qtt_generation;

void octopssp_qtt_init(size_t size_mb);
void octopssp_qtt_free(void);
void octopssp_qtt_clear(void);

bool octopssp_qtt_probe_white(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_qtt_write_white(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);

bool octopssp_qtt_probe_black(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen);
void octopssp_qtt_write_black(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen);
