// SPDX-License-Identifier: GPL-3.0-only
// RISC-V Microarchitectural Timing Research Framework
// T-Head C910 Compatible Version
// Uses time CSR instead of rdcycle (rdcycle is disabled in user mode)

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

typedef unsigned long u64;
typedef unsigned int  u32;
typedef unsigned char u8;

#define CACHE_LINE 64
#define ITERATIONS 100
#define LOOP_ITERATIONS 500

// ============================================================================
// Timing Measurement - Uses time CSR (T-Head C910 compatible)
// ============================================================================

static inline u64 get_time(void) {
    u64 t;
    asm volatile ("csrr %0, time" : "=r" (t));
    return t;
}

// ============================================================================
// Statistics
// ============================================================================

typedef struct {
    double mean;
    double stddev;
    u64 min;
    u64 max;
    u64 samples;
} Statistics;

static Statistics calc_stats(u64 *data, size_t n) {
    Statistics s = {0};
    if (n == 0) return s;
    
    u64 sum = 0;
    s.min = data[0];
    s.max = data[0];
    
    for (size_t i = 0; i < n; i++) {
        sum += data[i];
        if (data[i] < s.min) s.min = data[i];
        if (data[i] > s.max) s.max = data[i];
    }
    s.mean = (double)sum / n;
    s.samples = n;
    
    double var_sum = 0;
    for (size_t i = 0; i < n; i++) {
        double diff = (double)data[i] - s.mean;
        var_sum += diff * diff;
    }
    s.stddev = var_sum / n;
    
    return s;
}

// ============================================================================
// Test 1: Cache Timing Baseline
// ============================================================================

int test_timing_baseline(void) {
    printf("=== Test 1: Cache Timing Baseline ===\n\n");
    
    size_t size = 32 * 1024;
    u8 *mem = mmap(NULL, size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    
    memset(mem, 0xAA, size);
    
    // Warmup
    for (int i = 0; i < size; i += CACHE_LINE) {
        mem[i] = mem[i] + 1;
    }
    
    u64 times_l1[ITERATIONS];
    u64 times_l2[ITERATIONS];
    
    for (int i = 0; i < ITERATIONS; i++) {
        u64 start = get_time();
        volatile u8 c1 = mem[0];
        volatile u8 c2 = mem[8];
        u64 end = get_time();
        times_l1[i] = end - start;
        (void)c1; (void)c2;
        
        u64 start2 = get_time();
        volatile u8 c3 = mem[0];
        volatile u8 c4 = mem[256];
        u64 end2 = get_time();
        times_l2[i] = end2 - start2;
        (void)c3; (void)c4;
    }
    
    Statistics s1 = calc_stats(times_l1, ITERATIONS);
    Statistics s2 = calc_stats(times_l2, ITERATIONS);
    
    printf("L1 cache (same line):    mean=%.2f ns, stddev=%.2f\n", s1.mean, s1.stddev);
    printf("L2 cache (256B offset):   mean=%.2f ns, stddev=%.2f\n", s2.mean, s2.stddev);
    printf("Difference: %.2f ns\n\n", s2.mean - s1.mean);
    
    munmap(mem, size);
    return 0;
}

// ============================================================================
// Test 2: Branch Prediction
// ============================================================================

int test_branch_prediction(void) {
    printf("=== Test 2: Branch Prediction ===\n\n");
    
    u64 array[256];
    memset(array, 0, sizeof(array));
    
    u64 times_predictable[ITERATIONS * 10];
    u64 times_unpredictable[ITERATIONS * 10];
    
    for (int iter = 0; iter < ITERATIONS * 10; iter++) {
        u64 start = get_time();
        u64 sum = 0;
        for (int i = 0; i < 256; i += 16) {
            if ((i & 32) == 0) {
                sum += array[i];
            } else {
                sum += array[i] + 1;
            }
        }
        u64 end = get_time();
        times_predictable[iter] = end - start;
        (void)sum;
    }
    
    for (int iter = 0; iter < ITERATIONS * 10; iter++) {
        u64 start = get_time();
        u64 sum = 0;
        for (int i = 0; i < 256; i += 16) {
            int idx = i + ((iter * i) & 63);
            if (idx < 256) {
                sum += array[idx];
            }
        }
        u64 end = get_time();
        times_unpredictable[iter] = end - start;
        (void)sum;
    }
    
    Statistics sp = calc_stats(times_predictable, ITERATIONS * 10);
    Statistics su = calc_stats(times_unpredictable, ITERATIONS * 10);
    
    printf("Predictable branches:  mean=%.2f ns, stddev=%.2f\n", sp.mean, sp.stddev);
    printf("Unpredictable branch: mean=%.2f ns, stddev=%.2f\n", su.mean, su.stddev);
    printf("Difference: %.2f ns\n\n", su.mean - sp.mean);
    
    return 0;
}

// ============================================================================
// Test 3: RAS (Return Address Stack) Behavior
// ============================================================================

void *ras_test_1(void) { return __builtin_return_address(0); }
void *ras_test_2(void) { return ras_test_1(); }
void *ras_test_3(void) { return ras_test_2(); }
void *ras_test_4(void) { return ras_test_3(); }
void *ras_test_5(void) { return ras_test_4(); }

int test_ras_behavior(void) {
    printf("=== Test 3: RAS Behavior ===\n\n");
    
    u64 times_shallow[LOOP_ITERATIONS];
    u64 times_deep[LOOP_ITERATIONS];
    
    for (int i = 0; i < LOOP_ITERATIONS; i++) {
        u64 start = get_time();
        void *ret = ras_test_3();
        u64 end = get_time();
        times_shallow[i] = end - start;
        (void)ret;
    }
    
    for (int i = 0; i < LOOP_ITERATIONS; i++) {
        u64 start = get_time();
        void *ret = ras_test_5();
        u64 end = get_time();
        times_deep[i] = end - start;
        (void)ret;
    }
    
    Statistics ss = calc_stats(times_shallow, LOOP_ITERATIONS);
    Statistics sd = calc_stats(times_deep, LOOP_ITERATIONS);
    
    printf("Shallow calls (3 levels): mean=%.2f ns, stddev=%.2f\n", ss.mean, ss.stddev);
    printf("Deep calls (5 levels):    mean=%.2f ns, stddev=%.2f\n", sd.mean, sd.stddev);
    printf("Difference: %.2f ns\n\n", sd.mean - ss.mean);
    
    return 0;
}

// ============================================================================
// Test 4: Memory Side Channel
// ============================================================================

int test_memory_side_channel(void) {
    printf("=== Test 4: Memory Side Channel ===\n\n");
    
    u8 *secret = mmap(NULL, 16 * 4096, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    u8 *probe = mmap(NULL, 256 * 4096, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    
    if (secret == MAP_FAILED || probe == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    
    memset(secret, 0x42, 16 * 4096);
    memset(probe, 0, 256 * 4096);
    
    u64 times_pattern1[ITERATIONS * 10];
    u64 times_pattern2[ITERATIONS * 10];
    
    for (int iter = 0; iter < ITERATIONS * 10; iter++) {
        u64 start = get_time();
        volatile u8 sum = 0;
        for (int i = 0; i < 16; i++) {
            sum += secret[i * 4096];
        }
        u64 end = get_time();
        times_pattern1[iter] = end - start;
        (void)sum;
    }
    
    for (int iter = 0; iter < ITERATIONS * 10; iter++) {
        u64 start = get_time();
        volatile u8 sum = 0;
        for (int i = 0; i < 16; i++) {
            sum += secret[(i * 17 + 3) & 15];
        }
        u64 end = get_time();
        times_pattern2[iter] = end - start;
        (void)sum;
    }
    
    Statistics s1 = calc_stats(times_pattern1, ITERATIONS * 10);
    Statistics s2 = calc_stats(times_pattern2, ITERATIONS * 10);
    
    printf("Sequential access: mean=%.2f ns, stddev=%.2f\n", s1.mean, s1.stddev);
    printf("Random access:    mean=%.2f ns, stddev=%.2f\n", s2.mean, s2.stddev);
    printf("Difference: %.2f ns\n\n", s2.mean - s1.mean);
    
    munmap(secret, 16 * 4096);
    munmap(probe, 256 * 4096);
    
    return 0;
}

// ============================================================================
// Main
// ============================================================================

void print_banner(void) {
    printf("============================================\n");
    printf(" RISC-V Microarchitectural Timing Framework\n");
    printf(" T-Head C910 Compatible (time CSR)\n");
    printf("============================================\n\n");
}

int main(int argc, char *argv[]) {
    print_banner();
    
    int run_all = 1;
    int test_timing = 0;
    int test_branch = 0;
    int test_ras = 0;
    int test_memory = 0;
    
    if (argc > 1) {
        run_all = 0;
        for (int i = 1; i < argc; i++) {
            if (strcmp(argv[i], "-t") == 0) test_timing = 1;
            else if (strcmp(argv[i], "-b") == 0) test_branch = 1;
            else if (strcmp(argv[i], "-r") == 0) test_ras = 1;
            else if (strcmp(argv[i], "-m") == 0) test_memory = 1;
            else if (strcmp(argv[i], "-h") == 0) {
                printf("Usage: %s [options]\n", argv[0]);
                printf("  -t  Run cache timing test\n");
                printf("  -b  Run branch prediction test\n");
                printf("  -r  Run RAS behavior test\n");
                printf("  -m  Run memory side channel test\n");
                printf("  -a  Run all tests\n");
                return 0;
            } else if (strcmp(argv[i], "-a") == 0) run_all = 1;
        }
    }
    
    if (run_all || test_timing) test_timing_baseline();
    if (run_all || test_branch) test_branch_prediction();
    if (run_all || test_ras) test_ras_behavior();
    if (run_all || test_memory) test_memory_side_channel();
    
    printf("============================================\n");
    printf(" Research Complete\n");
    printf("============================================\n");
    
    return 0;
}
