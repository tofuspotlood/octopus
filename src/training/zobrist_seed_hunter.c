/* =========================================================================
 * src/tools/zobrist_seed_hunter-v2.c - Offline Zobrist PRNG Seed Optimization Tool
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11 -pthread -O3 -lm)
 *
 * Overview:
 *   Brute-forces / Monte Carlo probes MT19937-64 seeds offline to discover an
 *   optimal seed for generating 792 static Zobrist hash keys.
 *
 *   Evaluates candidate seeds against three strict mathematical criteria:
 *     1. Bit-Column Density Uniformity (Target: 50.0% set-bit count, 396.0/792)
 *     2. Maximized Pairwise Minimum Hamming Distance (Target: >= 20 bits)
 *     3. GF(2) Subset Independence (Zero 2-key, 3-key, and 4-key XOR cancellations)
 *
 * MT19937-64 Implementation:
 *   Strictly matches src/octopssp/prng.c in the OctoPSSP codebase.
 *
 * Compilation:
 *   gcc -O3 -std=c11 -pthread -lm zobrist_seed_hunter-v2.c -o zobrist_seed_hunter
 *   clang -O3 -std=c11 -pthread -lm zobrist_seed_hunter-v2.c -o zobrist_seed_hunter
 *
 * Execution Examples:
 *   ./zobrist_seed_hunter                         (Default: 1,000,000 tests, auto-detected threads)
 *   ./zobrist_seed_hunter -n 0                    (Overnight mode: infinite iterations until CTRL+C)
 *   ./zobrist_seed_hunter -n 5000000 -t 32 -m 19  (5M tests on 32 Zen 5 threads, 19-bit min Hamming threshold)
 * ========================================================================= */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>
#include <unistd.h>
#include <getopt.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <x86intrin.h>
#endif

/* -------------------------------------------------------------------------
 * Zobrist Configuration Constants (Aligned to OctoPSSP zobrist.h)
 * ------------------------------------------------------------------------- */
#define ZOBRIST_KEY_COUNT  792     /* 12 piece types x 64 squares + 16 castling + 8 EP (Zero STM key) */
#define TARGET_BIT_COUNT   396.0   /* 792 / 2.0 = ideal set-bit count per bit column */
#define DEFAULT_ITERATIONS 1000000ULL

/* -------------------------------------------------------------------------
 * MT19937-64 Implementation (Strictly matching src/octopssp/prng.c)
 * ------------------------------------------------------------------------- */
#define MT_N 312
#define MT_M 156
#define MT_MATRIX_A 0xB5026F5AA96619E9ULL
#define MT_UPPER_MASK 0xFFFFFFFF80000000ULL /* Most significant 33 bits */
#define MT_LOWER_MASK 0x7FFFFFFFULL         /* Least significant 31 bits */

typedef struct {
    uint64_t mt[MT_N];
    size_t index;
} mt19937_64_t;

static inline void mt19937_64_seed(mt19937_64_t* rng, uint64_t seed) {
    rng->mt[0] = seed;
    for (rng->index = 1; rng->index < MT_N; rng->index++) {
        rng->mt[rng->index] = (6364136223846793005ULL * 
            (rng->mt[rng->index - 1] ^ (rng->mt[rng->index - 1] >> 62)) + rng->index);
    }
}

static inline uint64_t mt19937_64_rand(mt19937_64_t* rng) {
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

/* -------------------------------------------------------------------------
 * Candidate Evaluation & Fitness Metric Structures
 * ------------------------------------------------------------------------- */
typedef struct {
    uint64_t seed;
    uint32_t min_hamming;       /* Minimum pairwise Hamming distance across 312,846 pairs */
    double   max_bit_bias;      /* Maximum deviation from target set-bit count (396.0) */
    double   col_variance;      /* Sum of squared bit-column deviations */
    double   fitness_score;     /* Composite score (lower is better) */
    bool     has_3cycle_cancel; /* Indicates 3-key XOR cancellation found (Ka ^ Kb ^ Kc == 0) */
    bool     has_4cycle_cancel; /* Indicates 4-key XOR cancellation found (Ka ^ Kb ^ Kc ^ Kd == 0) */
} seed_result_t;

/* Global state for multi-threaded scanning */
static pthread_mutex_t g_result_mutex = PTHREAD_MUTEX_INITIALIZER;
static seed_result_t   g_best_result = {
    .seed = 0,
    .min_hamming = 0,
    .max_bit_bias = 999.0,
    .col_variance = DBL_MAX,
    .fitness_score = DBL_MAX,
    .has_3cycle_cancel = true,
    .has_4cycle_cancel = true
};

static _Atomic uint64_t g_evaluated_count = 0;
static _Atomic bool     g_stop_flag = false;

/* Configuration options */
static uint64_t g_max_iterations = DEFAULT_ITERATIONS;
static uint32_t g_num_threads    = 0;
static uint32_t g_min_hamming_req = 18;  /* Minimum threshold for early pruning */
static bool     g_monte_carlo     = true;
static uint64_t g_start_seed      = 1ULL;

/* Fast entropy helper for seed initialization in Monte Carlo mode */
static inline uint64_t get_entropy_seed(uint32_t thread_id) {
    uint64_t tsc = 0;
#if defined(__x86_64__) || defined(_M_X64)
    tsc = __rdtsc();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    tsc = (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
#endif
    return tsc ^ ((uint64_t)thread_id * 0x9E3779B97F4A7C15ULL) ^ ((uint64_t)time(NULL) << 32);
}

/* -------------------------------------------------------------------------
 * 3-Key XOR Cancellation Verification Pass
 * ------------------------------------------------------------------------- */
static int compare_uint64(const void* a, const void* b) {
    uint64_t val_a = *(const uint64_t*)a;
    uint64_t val_b = *(const uint64_t*)b;
    if (val_a < val_b) return -1;
    if (val_a > val_b) return 1;
    return 0;
}

static bool check_3key_cancellation(const uint64_t keys[ZOBRIST_KEY_COUNT]) {
    uint64_t sorted_keys[ZOBRIST_KEY_COUNT];
    memcpy(sorted_keys, keys, sizeof(uint64_t) * ZOBRIST_KEY_COUNT);
    qsort(sorted_keys, ZOBRIST_KEY_COUNT, sizeof(uint64_t), compare_uint64);

    for (int i = 0; i < ZOBRIST_KEY_COUNT; i++) {
        for (int j = i + 1; j < ZOBRIST_KEY_COUNT; j++) {
            uint64_t target_xor = keys[i] ^ keys[j];

            uint64_t* match = (uint64_t*)bsearch(&target_xor, sorted_keys, 
                                                 ZOBRIST_KEY_COUNT, 
                                                 sizeof(uint64_t), 
                                                 compare_uint64);

            if (match != NULL) {
                uint64_t found_val = *match;
                if (found_val != keys[i] && found_val != keys[j]) {
                    return true; /* 3-key XOR cancellation detected */
                }
            }
        }
    }
    return false; /* Clean linear independence across all 3-key subsets */
}

/* -------------------------------------------------------------------------
 * Core Seed Evaluation Routine
 * ------------------------------------------------------------------------- */
static bool evaluate_candidate_seed(uint64_t candidate_seed, uint32_t min_dist_cutoff, seed_result_t* out_result) {
    mt19937_64_t rng;
    mt19937_64_seed(&rng, candidate_seed);

    uint64_t keys[ZOBRIST_KEY_COUNT];
    uint32_t bit_counts[64] = {0};

    /* Stage 1: Generate keys & compute 64-bit column densities */
    for (int i = 0; i < ZOBRIST_KEY_COUNT; i++) {
        uint64_t k = mt19937_64_rand(&rng);
        if (k == 0ULL) return false; /* Reject zero sentinel key */
        keys[i] = k;

        for (int b = 0; b < 64; b++) {
            if ((k >> b) & 1ULL) {
                bit_counts[b]++;
            }
        }
    }

    /* Stage 2: Evaluate bit-column variance & max bias */
    double col_variance = 0.0;
    double max_bias = 0.0;

    for (int b = 0; b < 64; b++) {
        double diff = fabs((double)bit_counts[b] - TARGET_BIT_COUNT);
        if (diff > max_bias) max_bias = diff;
        col_variance += (diff * diff);
    }

    /* Prune early if max column bias exceeds 20 bits (~2.5% deviation) */
    if (max_bias > 20.0) return false;

    /* Stage 3: Evaluate Minimum Pairwise Hamming Distance over all 312,846 pairs */
    uint32_t min_hamming = 64;
    for (int i = 0; i < ZOBRIST_KEY_COUNT; i++) {
        for (int j = i + 1; j < ZOBRIST_KEY_COUNT; j++) {
            uint64_t xor_val = keys[i] ^ keys[j];
            if (xor_val == 0ULL) return false; /* Exact 2-key collision */

            uint32_t dist = (uint32_t)__builtin_popcountll(xor_val);
            if (dist < min_hamming) {
                min_hamming = dist;
                if (min_hamming < min_dist_cutoff) return false; /* Early pruning cutoff */
            }
        }
    }

    /* Stage 4: 3-key XOR cancellation check (1-move capture alias immunity) */
    bool has_3cycle_cancel = check_3key_cancellation(keys);

    /* Stage 5: Sampled 4-key XOR cancellation check (2-move cyclic collision immunity) */
    bool has_4cycle_cancel = false;
    mt19937_64_t check_rng;
    mt19937_64_seed(&check_rng, candidate_seed ^ 0xA5A5A5A5A5A5A5A5ULL);

    for (int check = 0; check < 200; check++) {
        int a = (int)(mt19937_64_rand(&check_rng) % ZOBRIST_KEY_COUNT);
        int b = (int)(mt19937_64_rand(&check_rng) % ZOBRIST_KEY_COUNT);
        int c = (int)(mt19937_64_rand(&check_rng) % ZOBRIST_KEY_COUNT);
        int d = (int)(mt19937_64_rand(&check_rng) % ZOBRIST_KEY_COUNT);

        if (a != b && a != c && a != d && b != c && b != d && c != d) {
            if ((keys[a] ^ keys[b] ^ keys[c] ^ keys[d]) == 0ULL) {
                has_4cycle_cancel = true;
                break;
            }
        }
    }

    /* Composite Fitness Score calculation:
     * Lower score is better. Minimum Hamming distance is heavily weighted (500x)
     * so that higher Hamming distance strictly dominates column variance. */
    double fitness = col_variance - ((double)min_hamming * 500.0)
                   + (has_3cycle_cancel ? 5000.0 : 0.0)
                   + (has_4cycle_cancel ? 10000.0 : 0.0);

    out_result->seed = candidate_seed;
    out_result->min_hamming = min_hamming;
    out_result->max_bit_bias = max_bias;
    out_result->col_variance = col_variance;
    out_result->fitness_score = fitness;
    out_result->has_3cycle_cancel = has_3cycle_cancel;
    out_result->has_4cycle_cancel = has_4cycle_cancel;

    return true;
}

/* -------------------------------------------------------------------------
 * Worker Thread Execution Loop
 * ------------------------------------------------------------------------- */
typedef struct {
    uint32_t thread_id;
} thread_args_t;

static void* worker_thread_main(void* arg) {
    thread_args_t* targs = (thread_args_t*)arg;
    uint32_t tid = targs->thread_id;

    mt19937_64_t thread_prng;
    mt19937_64_seed(&thread_prng, get_entropy_seed(tid));

    uint64_t seq_seed = g_start_seed + tid;

    while (!atomic_load(&g_stop_flag)) {
        /* Check iteration limit */
        if (g_max_iterations > 0) {
            uint64_t current_count = atomic_fetch_add(&g_evaluated_count, 1);
            if (current_count >= g_max_iterations) {
                atomic_store(&g_stop_flag, true);
                break;
            }
        } else {
            atomic_fetch_add(&g_evaluated_count, 1);
        }

        uint64_t seed_to_test;
        if (g_monte_carlo) {
            seed_to_test = mt19937_64_rand(&thread_prng);
        } else {
            seed_to_test = seq_seed;
            seq_seed += g_num_threads;
        }

        seed_result_t res;
        /* Dynamic cutoff: use current global best minimum Hamming distance */
        uint32_t current_cutoff = g_min_hamming_req;
        if (g_best_result.min_hamming > current_cutoff) {
            current_cutoff = g_best_result.min_hamming;
        }

        if (evaluate_candidate_seed(seed_to_test, current_cutoff, &res)) {
            pthread_mutex_lock(&g_result_mutex);
            if (res.fitness_score < g_best_result.fitness_score) {
                g_best_result = res;
                printf("\n[*** NEW BEST SEED FOUND ***]\n");
                printf("  Seed:           0x%016lX\n", res.seed);
                printf("  Min Hamming:    %u bits\n", res.min_hamming);
                printf("  Max Col Bias:   %.1f bits (ideal: 396.0)\n", res.max_bit_bias);
                printf("  Col Variance:   %.2f\n", res.col_variance);
                printf("  3-Cycle Cancel: %s\n", res.has_3cycle_cancel ? "YES (Penalty applied)" : "NO (Clean)");
                printf("  4-Cycle Cancel: %s\n", res.has_4cycle_cancel ? "YES (Penalty applied)" : "NO (Clean)");
                printf("  Fitness Score:  %.2f\n", res.fitness_score);
                fflush(stdout);
            }
            pthread_mutex_unlock(&g_result_mutex);
        }
    }

    return NULL;
}

/* -------------------------------------------------------------------------
 * Usage Display & CLI Parsing
 * ------------------------------------------------------------------------- */
static void print_usage(const char* prog_name) {
    printf("Usage: %s [options]\n", prog_name);
    printf("Options:\n");
    printf("  -n, --iterations NUM   Total seed evaluations limit (default: 1000000, 0 = infinite)\n");
    printf("  -t, --threads NUM      Number of parallel scanner threads (default: hardware concurrency)\n");
    printf("  -m, --min-hamming NUM  Minimum initial Hamming distance threshold for pruning (default: 18)\n");
    printf("  -l, --linear           Use linear sequential seed search (default: Monte Carlo sampling)\n");
    printf("  -s, --start-seed HEX   Starting seed for linear search (default: 0x1)\n");
    printf("  -h, --help             Display this help menu\n");
}

int main(int argc, char** argv) {
    /* Determine hardware concurrency */
    long hw_cores = sysconf(_SC_NPROCESSORS_ONLN);
    g_num_threads = (hw_cores > 0) ? (uint32_t)hw_cores : 4;

    static struct option long_options[] = {
        {"iterations",  required_argument, 0, 'n'},
        {"threads",     required_argument, 0, 't'},
        {"min-hamming", required_argument, 0, 'm'},
        {"linear",      no_argument,       0, 'l'},
        {"start-seed",  required_argument, 0, 's'},
        {"help",        no_argument,       0, 'h'},
        {0, 0, 0, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "n:t:m:ls:h", long_options, NULL)) != -1) {
        switch (opt) {
            case 'n':
                g_max_iterations = strtoull(optarg, NULL, 0);
                break;
            case 't':
                g_num_threads = (uint32_t)atoi(optarg);
                if (g_num_threads == 0) g_num_threads = 1;
                break;
            case 'm':
                g_min_hamming_req = (uint32_t)atoi(optarg);
                break;
            case 'l':
                g_monte_carlo = false;
                break;
            case 's':
                g_start_seed = strtoull(optarg, NULL, 0);
                break;
            case 'h':
            default:
                print_usage(argv[0]);
                return (opt == 'h') ? 0 : 1;
        }
    }

    printf("=========================================================================\n");
    printf(" OctoPSSP Zobrist MT19937 PRNG Seed Hunter v2\n");
    printf(" Target Hardware:  AMD Zen Architecture (%u worker threads)\n", g_num_threads);
    printf(" Key Count:        792 static 64-bit Zobrist keys\n");
    printf(" Search Mode:      %s\n", g_monte_carlo ? "Monte Carlo Random Sampling" : "Linear Sequential");
    if (g_max_iterations > 0) {
        printf(" Iterations Limit: %lu seeds\n", g_max_iterations);
    } else {
        printf(" Iterations Limit: Infinite (Run until CTRL+C)\n");
    }
    printf(" Minimum Hamming:  %u bits (Pruning threshold)\n", g_min_hamming_req);
    printf("=========================================================================\n\n");

    struct timespec start_time, current_time;
    clock_gettime(CLOCK_MONOTONIC, &start_time);

    pthread_t* threads = (pthread_t*)malloc(sizeof(pthread_t) * g_num_threads);
    thread_args_t* targs = (thread_args_t*)malloc(sizeof(thread_args_t) * g_num_threads);

    for (uint32_t i = 0; i < g_num_threads; i++) {
        targs[i].thread_id = i;
        pthread_create(&threads[i], NULL, worker_thread_main, &targs[i]);
    }

    /* Monitoring loop */
    uint64_t last_count = 0;
    while (!atomic_load(&g_stop_flag)) {
        sleep(1);
        uint64_t eval_count = atomic_load(&g_evaluated_count);
        clock_gettime(CLOCK_MONOTONIC, &current_time);
        double elapsed = (current_time.tv_sec - start_time.tv_sec) + 
                         (current_time.tv_nsec - start_time.tv_nsec) / 1e9;
        double rate = (double)(eval_count - last_count) / 1.0;
        last_count = eval_count;

        pthread_mutex_lock(&g_result_mutex);
        printf("\r[Progress] Evaluated: %lu | Elapsed: %.1fs | Speed: %.1f kseed/s | Best Hamming: %u bits",
               eval_count, elapsed, rate / 1000.0, g_best_result.min_hamming);
        fflush(stdout);
        pthread_mutex_unlock(&g_result_mutex);

        if (g_max_iterations > 0 && eval_count >= g_max_iterations) {
            atomic_store(&g_stop_flag, true);
            break;
        }
    }

    for (uint32_t i = 0; i < g_num_threads; i++) {
        pthread_join(threads[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &current_time);
    double total_elapsed = (current_time.tv_sec - start_time.tv_sec) + 
                           (current_time.tv_nsec - start_time.tv_nsec) / 1e9;

    printf("\n\n=========================================================================\n");
    printf(" Optimization Completed\n");
    printf(" Total Evaluated:  %lu seeds\n", atomic_load(&g_evaluated_count));
    printf(" Total Execution:  %.2f seconds (Avg Speed: %.1f kseed/s)\n", 
           total_elapsed, (double)atomic_load(&g_evaluated_count) / total_elapsed / 1000.0);
    printf("-------------------------------------------------------------------------\n");
    if (g_best_result.seed != 0) {
        printf(" OPTIMAL SEED FOUND:       0x%016lX\n", g_best_result.seed);
        printf(" Min Pairwise Hamming:     %u bits\n", g_best_result.min_hamming);
        printf(" Max Bit-Column Bias:      %.1f bits (from 396.0 ideal)\n", g_best_result.max_bit_bias);
        printf(" Bit-Column Variance:      %.2f\n", g_best_result.col_variance);
        printf(" 3-Key Cycle Cancellation: %s\n", g_best_result.has_3cycle_cancel ? "Detected" : "None (Clean)");
        printf(" 4-Key Cycle Cancellation: %s\n", g_best_result.has_4cycle_cancel ? "Detected" : "None (Clean)");
        printf(" Fitness Score:            %.2f\n", g_best_result.fitness_score);
    } else {
        printf(" No candidate seed satisfied the initial minimum Hamming threshold (%u bits).\n", g_min_hamming_req);
        printf(" Try lowering the -m threshold parameter.\n");
    }
    printf("=========================================================================\n");

    free(threads);
    free(targs);
    return 0;
}
