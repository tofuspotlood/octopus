/* src/octopssp/prng.c - MT19937-64 Pseudo-Random Number Generator Implementation */

#include "prng.h"

#define MT_M 156
#define MT_MATRIX_A 0xB5026F5AA96619E9ULL
#define MT_UPPER_MASK 0xFFFFFFFF80000000ULL /* Most significant 33 bits */
#define MT_LOWER_MASK 0x7FFFFFFFULL         /* Least significant 31 bits */

void mt19937_64_seed(mt19937_64_t* rng, uint64_t seed) {
    rng->mt[0] = seed;
    for (rng->index = 1; rng->index < MT_N; rng->index++) {
        rng->mt[rng->index] = (6364136223846793005ULL * 
            (rng->mt[rng->index - 1] ^ (rng->mt[rng->index - 1] >> 62)) + rng->index);
    }
}

uint64_t mt19937_64_rand(mt19937_64_t* rng) {
    if (rng->index >= MT_N) {
        size_t i;
        for (i = 0; i < MT_N - MT_M; i++) {
            uint64_t x = (rng->mt[i] & MT_UPPER_MASK) | (rng->mt[i + 1] & MT_LOWER_MASK);
            rng->mt[i] = rng->mt[i + MT_M] ^ (x >> 1) ^ ((x & 1ULL) ? MT_MATRIX_A : 0ULL);
        }
        for (; i < MT_N - 1; i++) {
            uint64_t x = (rng->mt[i] & MT_UPPER_MASK) | (rng->mt[i + 1] & MT_LOWER_MASK);
            rng->mt[i] = rng->mt[i + (MT_M - MT_N)] ^ (x >> 1) ^ ((x & 1ULL) ? MT_MATRIX_A : 0ULL);
        }
        uint64_t x = (rng->mt[MT_N - 1] & MT_UPPER_MASK) | (rng->mt[0] & MT_LOWER_MASK);
        rng->mt[MT_N - 1] = rng->mt[MT_M - 1] ^ (x >> 1) ^ ((x & 1ULL) ? MT_MATRIX_A : 0ULL);
        rng->index = 0;
    }

    uint64_t x = rng->mt[rng->index++];
    x ^= (x >> 29) & 0x5555555555555555ULL;
    x ^= (x << 17) & 0x71D67FFFEDA60000ULL;
    x ^= (x << 37) & 0xFFF7EEE000000000ULL;
    x ^= (x >> 43);

    return x;
}

double mt19937_64_rand_double(mt19937_64_t* rng) {
    return (mt19937_64_rand(rng) >> 11) * (1.0 / 9007199254740992.0);
}
