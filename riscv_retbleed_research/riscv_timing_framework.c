// SPDX-License-Identifier: GPL-3.0-only
// RISC-V Microarchitectural Timing Research Framework
// 用于安全研究 - 分析时序侧信道和微架构行为

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sys/mman.h>

typedef uint64_t u64;
typedef uint32_t u32;
typedef uint8_t  u8;

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#define CACHE_LINE 64

// ============================================================================
// 周期测量 (RISC-V)
// ============================================================================

static inline u64 get_cycles(void) {
    u64 cycles;
    asm volatile ("rdcycle %0" : "=r" (cycles));
    return cycles;
}

static u64 get_time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (u64)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

// ============================================================================
// 统计工具
// ============================================================================

typedef struct {
    double mean;
    double stddev;
    double min;
    double max;
    u64 samples;
} Statistics;

static Statistics calc_stats(u64 *data, size_t n) {
    Statistics s = {0};
    if (n == 0) return s;
    
    double sum = 0;
    s.min = data[0];
    s.max = data[0];
    
    for (size_t i = 0; i < n; i++) {
        sum += data[i];
        if (data[i] < s.min) s.min = data[i];
        if (data[i] > s.max) s.max = data[i];
    }
    s.mean = sum / n;
    s.samples = n;
    
    double var_sum = 0;
    for (size_t i = 0; i < n; i++) {
        double diff = data[i] - s.mean;
        var_sum += diff * diff;
    }
    s.stddev = var_sum / n;
    
    return s;
}

// ============================================================================
// 基础时序测量
// ============================================================================

int test_timing_baseline(void) {
    printf("=== 实验1: 基础时序测量 ===\n");
    printf("目标: 建立L1/L2缓存访问基线\n\n");
    
    size_t size = 32 * 1024; // 32KB
    u8 *mem = mmap(NULL, size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    
    memset(mem, 0xAA, size);
    
    // 预热
    for (int i = 0; i < size; i += CACHE_LINE) {
        mem[i] = mem[i] + 1;
    }
    
    u64 times_l1[100];
    u64 times_l2[100];
    
    for (int i = 0; i < 100; i++) {
        // L1测试: 同一cache line
        u64 start = get_cycles();
        volatile u8 c1 = mem[0];
        volatile u8 c2 = mem[8];
        u64 end = get_cycles();
        times_l1[i] = end - start;
        (void)c1; (void)c2;
        
        // L2测试: 不同cache line (256字节间隔)
        u64 start2 = get_cycles();
        volatile u8 c3 = mem[0];
        volatile u8 c4 = mem[256];
        u64 end2 = get_cycles();
        times_l2[i] = end2 - start2;
        (void)c3; (void)c4;
    }
    
    Statistics s1 = calc_stats(times_l1, 100);
    Statistics s2 = calc_stats(times_l2, 100);
    
    printf("L1缓存 (同cache line): mean=%.2f, stddev=%.2f, min=%.0f, max=%.0f\n",
           s1.mean, s1.stddev, s1.min, s1.max);
    printf("L2缓存 (256B间隔):     mean=%.2f, stddev=%.2f, min=%.0f, max=%.0f\n",
           s2.mean, s2.stddev, s2.min, s2.max);
    
    double diff = s2.mean - s1.mean;
    printf("\nL1 vs L2差异: %.2f cycles\n", diff);
    
    if (diff > 10) {
        printf("分析: L2访问明显慢于L1，符合层级缓存预期\n");
    }
    
    munmap(mem, size);
    return 0;
}

// ============================================================================
// 分支预测分析
// ============================================================================

int test_branch_prediction(void) {
    printf("\n=== 实验2: 分支预测分析 ===\n");
    printf("目标: 检测分支预测对执行时间的影响\n\n");
    
    u64 array[256];
    memset(array, 0, sizeof(array));
    
    u64 times_predictable[1000];
    u64 times_unpredictable[1000];
    
    // 可预测模式: 总是走同一条路径
    for (int iter = 0; iter < 1000; iter++) {
        u64 start = get_cycles();
        u64 sum = 0;
        for (int i = 0; i < 256; i += 16) {
            // 总是访问偶数索引
            if ((i & 32) == 0) {
                sum += array[i];
            } else {
                sum += array[i] + 1;
            }
        }
        u64 end = get_cycles();
        times_predictable[iter] = end - start;
        (void)sum;
    }
    
    // 不可预测模式
    for (int iter = 0; iter < 1000; iter++) {
        u64 start = get_cycles();
        u64 sum = 0;
        // 使用地址生成伪随机模式
        for (int i = 0; i < 256; i += 16) {
            int idx = i + ((iter * i) & 63);
            if (idx < 256) {
                sum += array[idx];
            }
        }
        u64 end = get_cycles();
        times_unpredictable[iter] = end - start;
        (void)sum;
    }
    
    Statistics sp = calc_stats(times_predictable, 1000);
    Statistics su = calc_stats(times_unpredictable, 1000);
    
    printf("可预测分支:   mean=%.2f, stddev=%.2f\n", sp.mean, sp.stddev);
    printf("不可预测分支: mean=%.2f, stddev=%.2f\n", su.mean, su.stddev);
    
    double diff = su.mean - sp.mean;
    printf("\n差异: %.2f cycles\n", diff);
    
    if (diff > 5) {
        printf("分析: 检测到分支预测影响，差异显著\n");
    } else {
        printf("分析: 分支预测影响较小\n");
    }
    
    return 0;
}

// ============================================================================
// RAS (Return Address Stack) 行为
// ============================================================================

// 使用函数指针数组避免内联
typedef void *(*fn_ptr)(void);

extern void *ras_test_1(void);
extern void *ras_test_2(void);
extern void *ras_test_3(void);

void *ras_test_1(void) { return __builtin_return_address(0); }
void *ras_test_2(void) { return ras_test_1(); }
void *ras_test_3(void) { return ras_test_2(); }
void *ras_test_4(void) { return ras_test_3(); }
void *ras_test_5(void) { return ras_test_4(); }

int test_ras_behavior(void) {
    printf("\n=== 实验3: RAS行为分析 ===\n");
    printf("目标: 分析Return Address Stack特性\n\n");
    
    u64 times_shallow[500];
    u64 times_deep[500];
    
    // 浅层调用 (3层)
    for (int i = 0; i < 500; i++) {
        u64 start = get_cycles();
        void *ret = ras_test_3();
        u64 end = get_cycles();
        times_shallow[i] = end - start;
        (void)ret;
    }
    
    // 深层调用 (5层)
    for (int i = 0; i < 500; i++) {
        u64 start = get_cycles();
        void *ret = ras_test_5();
        u64 end = get_cycles();
        times_deep[i] = end - start;
        (void)ret;
    }
    
    Statistics ss = calc_stats(times_shallow, 500);
    Statistics sd = calc_stats(times_deep, 500);
    
    printf("浅层调用 (3层): mean=%.2f, stddev=%.2f\n", ss.mean, ss.stddev);
    printf("深层调用 (5层): mean=%.2f, stddev=%.2f\n", sd.mean, sd.stddev);
    
    double diff = sd.mean - ss.mean;
    printf("\n深度差异: %.2f cycles\n", diff);
    
    if (diff > 5) {
        printf("分析: RAS深度对调用时间有影响\n");
    } else {
        printf("分析: RAS行为稳定\n");
    }
    
    return 0;
}

// ============================================================================
// 内存侧信道
// ============================================================================

int test_memory_side_channel(void) {
    printf("\n=== 实验4: 内存侧信道分析 ===\n");
    printf("目标: 检测时序差异是否泄漏访问模式\n\n");
    
    // 分配测试内存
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
    
    u64 times_pattern1[1000];
    u64 times_pattern2[1000];
    
    // 模式1: 顺序访问
    for (int iter = 0; iter < 1000; iter++) {
        u64 start = get_cycles();
        volatile u8 sum = 0;
        for (int i = 0; i < 16; i++) {
            sum += secret[i * 4096];
        }
        u64 end = get_cycles();
        times_pattern1[iter] = end - start;
        (void)sum;
    }
    
    // 模式2: 跳跃访问
    for (int iter = 0; iter < 1000; iter++) {
        u64 start = get_cycles();
        volatile u8 sum = 0;
        for (int i = 0; i < 16; i++) {
            sum += secret[(i * 17 + 3) & 15];
        }
        u64 end = get_cycles();
        times_pattern2[iter] = end - start;
        (void)sum;
    }
    
    Statistics s1 = calc_stats(times_pattern1, 1000);
    Statistics s2 = calc_stats(times_pattern2, 1000);
    
    printf("顺序访问模式: mean=%.2f, stddev=%.2f\n", s1.mean, s1.stddev);
    printf("跳跃访问模式: mean=%.2f, stddev=%.2f\n", s2.mean, s2.stddev);
    
    double diff = s2.mean - s1.mean;
    printf("\n模式差异: %.2f cycles\n", diff);
    
    if (diff > 20) {
        printf("警告: 访问模式导致显著时序差异\n");
    } else {
        printf("分析: 时序差异在正常范围内\n");
    }
    
    munmap(secret, 16 * 4096);
    munmap(probe, 256 * 4096);
    
    return 0;
}

// ============================================================================
// 主程序
// ============================================================================

void print_banner(void) {
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║    RISC-V 微架构时序研究框架 v1.0                           ║\n");
    printf("║    用于安全研究 - 评估时序侧信道和微架构行为                 ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n\n");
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
                printf("用法: %s [选项]\n", argv[0]);
                printf("选项: -t (时序) -b (分支) -r (RAS) -m (内存) -a (全部)\n");
                return 0;
            } else if (strcmp(argv[i], "-a") == 0) run_all = 1;
        }
    }
    
    if (run_all || test_timing) test_timing_baseline();
    if (run_all || test_branch) test_branch_prediction();
    if (run_all || test_ras) test_ras_behavior();
    if (run_all || test_memory) test_memory_side_channel();
    
    printf("\n╔══════════════════════════════════════════════════════════════╗\n");
    printf("║ 研究完成 - 结果分析                                          ║\n");
    printf("╠══════════════════════════════════════════════════════════════╣\n");
    printf("║ 1. 基础时序: 提供缓存层级性能基线数据                         ║\n");
    printf("║ 2. 分支预测: 评估分支预测器行为特性                           ║\n");
    printf("║ 3. RAS行为: 分析返回地址栈特性                               ║\n");
    printf("║ 4. 内存侧信道: 检测潜在的时序泄漏                            ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n");
    
    return 0;
}
