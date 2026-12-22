/* tools/zobrist_mitm_n6_checker.c */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

#define ZOBRIST_KEYS 793
#define TOTAL_TRIPLETS 82803376ULL /* C(793, 3) = (793 * 792 * 791) / 6 */

/* Candidate Seed to Prove */
/* #define TARGET_SEED 0xB2D2E61D378EDE06ULL */
#define TARGET_SEED 0x1EA90B554293A9AFULL

typedef struct {
    uint64_t hash;
    uint16_t i;
    uint16_t j;
    uint16_t k;
} TripletEntry;

/* Standard MT19937-64 PRNG implementation for deterministic key generation */
typedef struct {
    uint64_t mt[312];
    int mti;
} mt64_t;

static void mt64_init(mt64_t* rng, uint64_t seed) {
    rng->mt[0] = seed;
    for (rng->mti = 1; rng->mti < 312; rng->mti++) {
        rng->mt[rng->mti] = (6364136223846793005ULL * 
            (rng->mt[rng->mti - 1] ^ (rng->mt[rng->mti - 1] >> 62)) + rng->mti);
    }
}

static uint64_t mt64_rand(mt64_t* rng) {
    static const uint64_t mag01[2] = {0ULL, 0xB5026F5AA96619E9ULL};
    uint64_t x;
    int kk;

    if (rng->mti >= 312) {
        for (kk = 0; kk < 312 - 156; kk++) {
            x = (rng->mt[kk] & 0xFFFFFFFF80000000ULL) | (rng->mt[kk + 1] & 0x7FFFFFFFULL);
            rng->mt[kk] = rng->mt[kk + 156] ^ (x >> 1) ^ mag01[x & 1ULL];
        }
        for (; kk < 312 - 1; kk++) {
            x = (rng->mt[kk] & 0xFFFFFFFF80000000ULL) | (rng->mt[kk + 1] & 0x7FFFFFFFULL);
            rng->mt[kk] = rng->mt[kk + (156 - 312)] ^ (x >> 1) ^ mag01[x & 1ULL];
        }
        x = (rng->mt[311] & 0xFFFFFFFF80000000ULL) | (rng->mt[0] & 0x7FFFFFFFULL);
        rng->mt[311] = rng->mt[155] ^ (x >> 1) ^ mag01[x & 1ULL];
        rng->mti = 0;
    }

    x = rng->mt[rng->mti++];
    x ^= (x >> 29) & 0x5555555555555555ULL;
    x ^= (x << 17) & 0x71D67FFFEDA60000ULL;
    x ^= (x << 37) & 0xFFF7EEE000000000ULL;
    x ^= (x >> 43);
    return x;
}

/* Comparison function for sorting 64-bit triplet hashes */
static int compare_triplets(const void* a, const void* b) {
    uint64_t ha = ((const TripletEntry*)a)->hash;
    uint64_t hb = ((const TripletEntry*)b)->hash;
    if (ha < hb) return -1;
    if (ha > hb) return 1;
    return 0;
}

/* Helper to check if two triplets share any indices */
static inline bool is_disjoint(const TripletEntry* t1, const TripletEntry* t2) {
    return (t1->i != t2->i && t1->i != t2->j && t1->i != t2->k &&
            t1->j != t2->i && t1->j != t2->j && t1->j != t2->k &&
            t1->k != t2->i && t1->k != t2->j && t1->k != t2->k);
}

int main(void) {
    printf("=========================================================\n");
    printf("  OctoPSSP Zobrist N=6 Meet-in-the-Middle Proof Checker  \n");
    printf("=========================================================\n");
    printf("Target Seed: 0x%016llux\n", (unsigned long long)TARGET_SEED);
    printf("Allocating memory for %llu triplets (~1.32 GB)... ", TOTAL_TRIPLETS);
    fflush(stdout);

    TripletEntry* triplets = (TripletEntry*)malloc(TOTAL_TRIPLETS * sizeof(TripletEntry));
    if (!triplets) {
        fprintf(stderr, "\nERROR: Memory allocation failed!\n");
        return EXIT_FAILURE;
    }
    printf("DONE.\n");

    /* Step 1: Generate 793 static Zobrist keys */
    uint64_t keys[ZOBRIST_KEYS];
    mt64_t rng;
    mt64_init(&rng, TARGET_SEED);
    for (int i = 0; i < ZOBRIST_KEYS; i++) {
        keys[i] = mt64_rand(&rng);
    }

    /* Step 2: Compute all C(793, 3) triplet XOR combinations */
    printf("Generating 82.8M triplet XOR combinations... ");
    fflush(stdout);
    clock_t start_time = clock();

    uint64_t idx = 0;
    for (uint16_t i = 0; i < ZOBRIST_KEYS - 2; i++) {
        for (uint16_t j = i + 1; j < ZOBRIST_KEYS - 1; j++) {
            uint64_t hash_ij = keys[i] ^ keys[j];
            for (uint16_t k = j + 1; k < ZOBRIST_KEYS; k++) {
                triplets[idx].hash = hash_ij ^ keys[k];
                triplets[idx].i = i;
                triplets[idx].j = j;
                triplets[idx].k = k;
                idx++;
            }
        }
    }
    printf("DONE (%llu generated).\n", (unsigned long long)idx);

    /* Step 3: Sort the triplet table by hash */
    printf("Sorting 82.8M entries by 64-bit hash... ");
    fflush(stdout);
    qsort(triplets, TOTAL_TRIPLETS, sizeof(TripletEntry), compare_triplets);
    printf("DONE.\n");

    /* Step 4: Scan for matching hashes across disjoint index sets */
    printf("Scanning for N=6 cancellations (matching disjoint triplets)... ");
    fflush(stdout);

    uint64_t n6_cancellations = 0;
    for (uint64_t a = 0; a < TOTAL_TRIPLETS - 1; a++) {
        uint64_t b = a + 1;
        while (b < TOTAL_TRIPLETS && triplets[a].hash == triplets[b].hash) {
            if (is_disjoint(&triplets[a], &triplets[b])) {
                n6_cancellations++;
                printf("\n[PROVED COLLISION] N=6 Cancellation Found:\n");
                printf("  Triplet 1: Keys [%u, %u, %u]\n", triplets[a].i, triplets[a].j, triplets[a].k);
                printf("  Triplet 2: Keys [%u, %u, %u]\n", triplets[b].i, triplets[b].j, triplets[b].k);
                printf("  Combined XOR: 0x0000000000000000ULL\n");
            }
            b++;
        }
    }

    clock_t end_time = clock();
    double elapsed_sec = (double)(end_time - start_time) / CLOCKS_PER_SEC;

    printf("\n=========================================================\n");
    printf("  PROOF RESULT SUMMARY                                   \n");
    printf("=========================================================\n");
    printf("Execution Time:        %.3f seconds\n", elapsed_sec);
    printf("N=6 Cancellation Count: %llu\n", (unsigned long long)n6_cancellations);

    if (n6_cancellations == 0) {
        printf("STATUS: 100%% MATHEMATICALLY PROVED (Zero N=6 Cancellations)\n");
    } else {
        printf("STATUS: REJECTED (%llu N=6 Cancellations Detected)\n", (unsigned long long)n6_cancellations);
    }
    printf("=========================================================\n");

    free(triplets);
    return n6_cancellations == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
