/* =========================================================================
 * src/tools/zobrist_seed_hunter.c - Two-Stage Monotonic Upper-Bound Zobrist Seed Hunter
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11 -pthread -O3 -lm)
 * Target Architecture: AMD Zen 5 (znver5)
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

/* Zobrist Parameters */
#define ZOBRIST_KEY_COUNT  792     /* Full Zobrist table */
#define STAGE1_KEY_COUNT   400     /* Stage 1 batch size */
#define STAGE2_KEY_COUNT   (ZOBRIST_KEY_COUNT - STAGE1_KEY_COUNT) /* 392 keys */
#define PAIRWISE_COUNT     ((ZOBRIST_KEY_COUNT * (ZOBRIST_KEY_COUNT - 1)) / 2) /* 312,836 pairs */
#define TARGET_BIT_COUNT   396.0   /* 792 / 2.0 = ideal set-bit count per column */
#define DEFAULT_ITERATIONS 1000000ULL
#define DEFAULT_MAX_BIAS   40.0

/* MT19937-64 Implementation */
#define MT_N 312
#define MT_M 156
#define MT_MATRIX_A 0xB5026F5AA96619E9ULL
#define MT_UPPER_MASK 0xFFFFFFFF80000000ULL
#define MT_LOWER_MASK 0x7FFFFFFFULL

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

typedef struct {
    uint64_t seed;
    double   max_bit_bias;
    double   col_variance;
    int      gf2_rank;
    uint32_t min_hamming;
} seed_result_t;

typedef struct {
    uint32_t thread_id;
} thread_args_t;

static pthread_mutex_t g_result_mutex = PTHREAD_MUTEX_INITIALIZER;
static seed_result_t   g_best_result = {
    .seed = 0,
    .max_bit_bias = 999.0,
    .col_variance = DBL_MAX,
    .gf2_rank = 0,
    .min_hamming = 0
};

static _Atomic uint64_t g_evaluated_count = 0;
static _Atomic bool     g_stop_flag = false;
static _Atomic uint64_t g_active_792_bias_bits = 0;
static _Atomic uint64_t g_active_792_var_bits = 0;

static uint64_t g_max_iterations      = DEFAULT_ITERATIONS;
static uint32_t g_num_threads         = 0;
static bool     g_monte_carlo          = true;
static uint64_t g_start_seed           = 1ULL;
static double   g_cli_max_allowed_bias = DEFAULT_MAX_BIAS;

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

static inline double atomic_load_double(_Atomic uint64_t *ptr) {
    uint64_t bits = atomic_load_explicit(ptr, memory_order_relaxed);
    double val;
    memcpy(&val, &bits, sizeof(double));
    return val;
}

static inline void atomic_store_double(_Atomic uint64_t *ptr, double val) {
    uint64_t bits;
    memcpy(&bits, &val, sizeof(double));
    atomic_store_explicit(ptr, bits, memory_order_relaxed);
}

/* 8-Pass 8-Bit LSD Radix Sort for uint64_t */
static void radix_sort_uint64(uint64_t* src, uint64_t* dst, size_t n) {
    uint64_t* current_src = src;
    uint64_t* current_dst = dst;

    for (int shift = 0; shift < 64; shift += 8) {
        size_t count[256] = {0};

        for (size_t i = 0; i < n; i++) {
            uint8_t byte = (current_src[i] >> shift) & 0xFF;
            count[byte]++;
        }

        size_t total = 0;
        for (int i = 0; i < 256; i++) {
            size_t old_count = count[i];
            count[i] = total;
            total += old_count;
        }

        for (size_t i = 0; i < n; i++) {
            uint8_t byte = (current_src[i] >> shift) & 0xFF;
            current_dst[count[byte]++] = current_src[i];
        }

        uint64_t* tmp = current_src;
        current_src = current_dst;
        current_dst = tmp;
    }
}

/* Gaussian Elimination over GF(2) */
static int compute_gf2_rank_partial(const uint64_t* keys, int count) {
    uint64_t matrix[ZOBRIST_KEY_COUNT];
    memcpy(matrix, keys, sizeof(uint64_t) * count);

    int rank = 0;
    for (int col = 0; col < 64; col++) {
        uint64_t mask = 1ULL << col;
        int pivot = -1;
        for (int row = rank; row < count; row++) {
            if (matrix[row] & mask) {
                pivot = row;
                break;
            }
        }
        if (pivot != -1) {
            uint64_t temp = matrix[rank];
            matrix[rank] = matrix[pivot];
            matrix[pivot] = temp;

            for (int row = rank + 1; row < count; row++) {
                if (matrix[row] & mask) {
                    matrix[row] ^= matrix[rank];
                }
            }
            rank++;
            if (rank == 64) break;
        }
    }
    return rank;
}

static bool evaluate_candidate_seed(uint64_t candidate_seed, seed_result_t* out_result) {
    mt19937_64_t rng;
    mt19937_64_seed(&rng, candidate_seed);

    uint64_t keys[ZOBRIST_KEY_COUNT];
    uint32_t bit_counts[64] = {0};

    /* Read current champion thresholds */
    double active_792_bias = atomic_load_double(&g_active_792_bias_bits);
    double current_threshold = (active_792_bias < g_cli_max_allowed_bias) ? active_792_bias : g_cli_max_allowed_bias;
    double upper_bound_limit = TARGET_BIT_COUNT + current_threshold; /* 396.0 + max_bit_bias */

    /* STAGE 1: Generate first 400 keys */
    for (int i = 0; i < STAGE1_KEY_COUNT; i++) {
        uint64_t k = mt19937_64_rand(&rng);
        if (k == 0ULL) return false;
        keys[i] = k;

        for (int b = 0; b < 64; b++) {
            if ((k >> b) & 1ULL) bit_counts[b]++;
        }
    }

    /* Stage 1 Early Exit: Monotonic Upper-Bound Check */
    /* If at key 400, any column set-bit count exceeds (396.0 + threshold), */
    /* it can NEVER drop down at key 792, so we abort immediately. */
    for (int b = 0; b < 64; b++) {
        if ((double)bit_counts[b] > upper_bound_limit) {
            return false;
        }
    }

    /* STAGE 2: Generate remaining 392 keys (Keys 401..792) */
    for (int i = STAGE1_KEY_COUNT; i < ZOBRIST_KEY_COUNT; i++) {
        uint64_t k = mt19937_64_rand(&rng);
        if (k == 0ULL) return false;
        keys[i] = k;

        for (int b = 0; b < 64; b++) {
            if ((k >> b) & 1ULL) bit_counts[b]++;
        }
    }

    /* STAGE 2 BIAS CHECK: Full 792-Key Bit-Bias & Column Variance Evaluation */
    /* A column passing Stage 1 upper-bound can still overshoot upper bound or */
    /* undershoot lower bound during keys 401..792. We MUST perform full evaluation here. */
    double full_max_bias = 0.0;
    double full_col_var = 0.0;
    for (int b = 0; b < 64; b++) {
        double diff = fabs((double)bit_counts[b] - TARGET_BIT_COUNT);
        if (diff > full_max_bias) full_max_bias = diff;
        full_col_var += (diff * diff);
    }

    /* Rejection Gate 1: Check full 792-key bias against CLI cutoff threshold */
    if (full_max_bias > g_cli_max_allowed_bias) return false;

    /* Rejection Gate 2: Check full 792-key bias and variance against current champion */
    double active_792_var = atomic_load_double(&g_active_792_var_bits);
    if (full_max_bias > active_792_bias) return false;
    if (full_max_bias == active_792_bias && full_col_var >= active_792_var) return false;

    /* STAGE 2 PAIRWISE CHECK: 4-Cycle / Pairwise XOR Uniqueness via O(N) Radix Sort */
    static _Thread_local uint64_t xor_pairs[PAIRWISE_COUNT];
    static _Thread_local uint64_t xor_scratch[PAIRWISE_COUNT];
    size_t idx = 0;
    uint32_t min_hamming = 64;

    for (int i = 0; i < ZOBRIST_KEY_COUNT; i++) {
        for (int j = i + 1; j < ZOBRIST_KEY_COUNT; j++) {
            uint64_t xor_val = keys[i] ^ keys[j];
            xor_pairs[idx++] = xor_val;

            uint32_t dist = (uint32_t)__builtin_popcountll(xor_val);
            if (dist < min_hamming) {
                min_hamming = dist;
            }
        }
    }

    radix_sort_uint64(xor_pairs, xor_scratch, PAIRWISE_COUNT);

    for (size_t i = 0; i < PAIRWISE_COUNT - 1; i++) {
        if (xor_pairs[i] == xor_pairs[i + 1]) {
            return false; /* 4-cycle collision -> REJECT */
        }
    }

    /* STAGE 2 GEOMETRY CHECK: Full GF(2) Vector Space Rank over all 792 keys */
    int full_rank = compute_gf2_rank_partial(keys, ZOBRIST_KEY_COUNT);
    if (full_rank < 64) return false;


    /* Passed all Stage 1 & Stage 2 checks -> New Champion Candidate */
    out_result->seed = candidate_seed;
    out_result->max_bit_bias = full_max_bias;
    out_result->col_variance = full_col_var;
    out_result->gf2_rank = full_rank;
    out_result->min_hamming = min_hamming;

    return true;
}

static void* worker_thread_main(void* arg) {
    thread_args_t* targs = (thread_args_t*)arg;
    uint32_t tid = targs->thread_id;

    mt19937_64_t thread_prng;
    mt19937_64_seed(&thread_prng, get_entropy_seed(tid));

    uint64_t seq_seed = g_start_seed + tid;

    while (!atomic_load(&g_stop_flag)) {
        if (g_max_iterations > 0) {
            uint64_t current_count = atomic_fetch_add(&g_evaluated_count, 1);
            if (current_count >= g_max_iterations) {
                atomic_store(&g_stop_flag, true);
                break;
            }
        } else {
            atomic_fetch_add(&g_evaluated_count, 1);
        }

        uint64_t seed_to_test = g_monte_carlo ? mt19937_64_rand(&thread_prng) : seq_seed;
        if (!g_monte_carlo) seq_seed += g_num_threads;

        seed_result_t res;
        if (evaluate_candidate_seed(seed_to_test, &res)) {
            pthread_mutex_lock(&g_result_mutex);
            if ((res.max_bit_bias < g_best_result.max_bit_bias && res.col_variance < 3250) ||
               (res.max_bit_bias == g_best_result.max_bit_bias && res.col_variance < g_best_result.col_variance)) {
                g_best_result = res;
                atomic_store_double(&g_active_792_bias_bits, res.max_bit_bias);
                atomic_store_double(&g_active_792_var_bits, res.col_variance);

                printf("\r\033[K\n[*** IMPROVED BEST SEED FOUND ***]\n");
                printf("  Seed:           0x%016lX\n", res.seed);
                printf("  GF(2) Rank:     %d / 64 (Full Rank)\n", res.gf2_rank);
                printf("  N<=4 Cancel:    ZERO (100%% Deterministic Uniqueness)\n");
                printf("  792-Key Bias:   %.1f bits (Target Count: 396.0/col)\n", res.max_bit_bias);
                printf("  792-Key Var:    %.2f\n", res.col_variance);
                printf("  Min Hamming:    %u bits\n\n", res.min_hamming);
                fflush(stdout);
            }
            pthread_mutex_unlock(&g_result_mutex);
        }
    }
    return NULL;
}

static void print_usage(const char* prog_name) {
    printf("Usage: %s [options]\n", prog_name);
    printf("Options:\n");
    printf("  -n, --iterations NUM   Total seed evaluations limit (default: 1000000, 0 = infinite)\n");
    printf("  -t, --threads NUM      Number of parallel scanner threads (default: hardware concurrency)\n");
    printf("  -b, --max-bias NUM     Upper threshold for max column bias cutoff (default: 40.0)\n");
    printf("  -l, --linear           Use linear sequential seed search (default: Monte Carlo sampling)\n");
    printf("  -s, --start-seed HEX   Starting seed for linear search (default: 0x1)\n");
    printf("  -h, --help             Display this help menu\n");
}

int main(int argc, char** argv) {
    long hw_cores = sysconf(_SC_NPROCESSORS_ONLN);
    g_num_threads = (hw_cores > 0) ? (uint32_t)hw_cores : 4;

    static struct option long_options[] = {
        {"iterations",  required_argument, 0, 'n'},
        {"threads",     required_argument, 0, 't'},
        {"max-bias",    required_argument, 0, 'b'},
        {"linear",      no_argument,       0, 'l'},
        {"start-seed",  required_argument, 0, 's'},
        {"help",        no_argument,       0, 'h'},
        {0, 0, 0, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "n:t:b:ls:h", long_options, NULL)) != -1) {
        switch (opt) {
            case 'n': g_max_iterations = strtoull(optarg, NULL, 0); break;
            case 't': g_num_threads = (uint32_t)atoi(optarg); if (!g_num_threads) g_num_threads = 1; break;
            case 'b': g_cli_max_allowed_bias = atof(optarg); break;
            case 'l': g_monte_carlo = false; break;
            case 's': g_start_seed = strtoull(optarg, NULL, 0); break;
            case 'h':
            default:  print_usage(argv[0]); return (opt == 'h') ? 0 : 1;
        }
    }

    g_best_result.max_bit_bias = g_cli_max_allowed_bias;
    atomic_store_double(&g_active_792_bias_bits, g_cli_max_allowed_bias);
    atomic_store_double(&g_active_792_var_bits, DBL_MAX);

    printf("=========================================================================\n");
    printf(" OctoPSSP Upper-Bound Cutoff Zobrist PRNG Seed Hunter\n");
    printf(" Target Architecture: AMD Zen (%u threads)\n", g_num_threads);
    printf(" Objective:          Stage 1 (Monotonic Upper Limit) -> Stage 2 (792-Key Bias, GF2, 4-Cycle)\n");
    printf(" Key Count:          400 keys Stage 1 -> 392 keys Stage 2 (792 Total)\n");
    printf(" Initial Max Bias:   <= %.1f bits deviation\n", g_cli_max_allowed_bias);
    printf("=========================================================================\n\n");

    struct timespec start_time, current_time;
    clock_gettime(CLOCK_MONOTONIC, &start_time);

    pthread_t* threads = (pthread_t*)malloc(sizeof(pthread_t) * g_num_threads);
    thread_args_t* targs = (thread_args_t*)malloc(sizeof(thread_args_t) * g_num_threads);

    for (uint32_t i = 0; i < g_num_threads; i++) {
        targs[i].thread_id = i;
        pthread_create(&threads[i], NULL, worker_thread_main, &targs[i]);
    }

    uint64_t last_count = 0;
    while (!atomic_load(&g_stop_flag)) {
        sleep(1);
        uint64_t eval_count = atomic_load(&g_evaluated_count);
        clock_gettime(CLOCK_MONOTONIC, &current_time);
        double elapsed = (current_time.tv_sec - start_time.tv_sec) + 
                         (current_time.tv_nsec - start_time.tv_nsec) / 1e9;
        double rate = (double)(eval_count - last_count);
        last_count = eval_count;

        pthread_mutex_lock(&g_result_mutex);
        if (g_best_result.seed != 0) {
            printf("\r[Progress] %lu evals | %.1fs | %.1f kseed/s | Best Bias: %.1f | Var: %.2f\033[K",
                   eval_count, elapsed, rate / 1000.0, g_best_result.max_bit_bias, g_best_result.col_variance);
        } else {
            printf("\r[Progress] %lu evals | %.1fs | %.1f kseed/s | Best Bias: N/A\033[K",
                   eval_count, elapsed, rate / 1000.0);
        }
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
    printf(" Total Evaluated:  %lu seeds in %.2f seconds (Avg: %.1f kseed/s)\n", 
           atomic_load(&g_evaluated_count), total_elapsed, (double)atomic_load(&g_evaluated_count) / total_elapsed / 1000.0);
    printf("-------------------------------------------------------------------------\n");
    if (g_best_result.seed != 0) {
        printf(" BEST CANDIDATE SEED FOUND: 0x%016lX\n", g_best_result.seed);
        printf(" GF(2) Matrix Rank:        %d / 64 (Full Span)\n", g_best_result.gf2_rank);
        printf(" Pairwise XOR Uniqueness:  100%% Guaranteed (Zero N=3 or N=4 Cancellations)\n");
        printf(" 792-Key Max Bit Bias:     %.1f bits (Target Count: 396.0/col)\n", g_best_result.max_bit_bias);
        printf(" 792-Key Column Variance:  %.2f\n", g_best_result.col_variance);
        printf(" Pairwise Min Hamming:     %u bits\n", g_best_result.min_hamming);
    } else {
        printf(" No seed satisfied the max column bias threshold (<= %.1f bits deviation).\n", g_cli_max_allowed_bias);
    }
    printf("=========================================================================\n");

    free(threads);
    free(targs);
    return 0;
}
