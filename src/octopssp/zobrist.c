/* src/octopssp/zobrist.c - MT19937-64 Collision-Checked Initialization */

#include "zobrist.h"
#include "prng.h"
#include <stddef.h>

zobrist_keys_t zobrist;

void octopssp_zobrist_init(void) {
    static bool g_zobrist_initialized = false;
    if (g_zobrist_initialized) {
        return;
    }

    mt19937_64_t rng;
    mt19937_64_seed(&rng, ZOBRIST_OPTIMAL_SEED); /* Fixed seed for cross-platform reproducibility */

    /* Typecast the struct instance directly to a flat array */
    uint64_t* flat_keys = (uint64_t*)&zobrist;
    size_t k = 0;

    while (k < ZOBRIST_TOTAL_KEYS) {
        uint64_t candidate = mt19937_64_rand(&rng);

        /* Sentinel Check: Reject 0ULL */
        if (candidate == 0ULL) {
            continue;
        }

        /* Rejection Sampling: Check collision against all previously placed keys */
        bool collision = false;
        for (size_t i = 0; i < k; i++) {
            if (flat_keys[i] == candidate) {
                collision = true;
                break;
            }
        }

        if (!collision) {
            flat_keys[k++] = candidate;
        }
    }

    g_zobrist_initialized = true;
}
