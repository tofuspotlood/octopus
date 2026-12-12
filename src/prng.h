/* src/octopssp/prng.h - MT19937-64 Pseudo-Random Number Generator Header */
#ifndef OCTOPUS_PRNG_H
#define OCTOPUS_PRNG_H

#include <stdint.h>
#include <stddef.h>

#define MT_N 312

typedef struct {
    uint64_t mt[MT_N];
    size_t index;
} mt19937_64_t;

/**
 * @brief Initializes the MT19937-64 state with a 64-bit seed.
 * @param rng Pointer to MT19937-64 PRNG context.
 * @param seed Fixed or dynamic 64-bit seed value.
 */
void mt19937_64_seed(mt19937_64_t* rng, uint64_t seed);

/**
 * @brief Generates a pseudo-random 64-bit unsigned integer.
 * @param rng Pointer to MT19937-64 PRNG context.
 * @return 64-bit pseudo-random value.
 */
uint64_t mt19937_64_rand(mt19937_64_t* rng);

/**
 * @brief Generates a pseudo-random double in the range [0.0, 1.0).
 * @param rng Pointer to MT19937-64 PRNG context.
 * @return Double precision float in [0.0, 1.0).
 */
double mt19937_64_rand_double(mt19937_64_t* rng);

#endif /* OCTOPUS_PRNG_H */

