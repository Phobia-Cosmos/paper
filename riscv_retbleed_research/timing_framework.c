// SPDX-License-Identifier: GPL-3.0-only
// RISC-V Microarchitectural Research Framework
// 用于安全研究 - 分析时序侧信道和预测器行为
// 注意: 此代码不包含任何攻击利用，仅供研究分析

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <sys/mman.h>
#include <unistd.h>

// ============================================================================
// 基础类型定义
// ============================================================================
typedef uint64_t u64;
typedef uint8_t  u8;

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

// ============================================================================
// RISC-V 周期测量
// ============================================================================

// 获取CPU周期数 (用户态可用，但可能受频率缩放影响)
static inline u64 get_cycles(void) {
    u64 cycles;
    asm volatile ("rdcycle %0" : "=r" (cycles));
    return cycles;
}

// 获取时间 (纳秒级，更稳定)
static inline u64 get_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (u64)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}

// ============================================================================
// 内存屏障 (RISC-V vs x86)
// ============================================================================

// RISC-V fence指令
// fence iorw,iorw = 序列化所有内存I/O操作
#define mb()           asm volatile("fence iorw,iorw" ::: "memory")
#define mb_read()      asm volatile("fence r,r" ::: "memory")
#define mb_write()     asm volatile("fence w,w" ::: "memory")

// RISC-V没有等效的lfence/sfence用于普通内存
// 但sfence可用于序列化store buffer
#define sfence()       asm volatile("sfence.vma" ::: "memory")

// 序列化宏 - 确保指令顺序
#define SERIALIZE()    asm volatile("fence" ::: "memory")

// ============================================================================
// 缓存操作框架 (架构相关)
// ============================================================================

// RISC-V标准ISA没有用户态cache flush
// 不同的实现有不同的方法:
// - SiFive: cflush.d.l1
// - T-Head: 特定扩展
// - QEMU: 可能不支持

// 临时解决方案: 使用cache line striding
// 这不是一个真正的cache flush，但可以减少缓存影响
static void cache_line_stride(volatile void *ptr, size_t size) {
    volatile char *p = (volatile char *)ptr;
    size_t stride = 64; // 典型cache line大小
    
    // 访问每个cache line
    for (size_t i = 0; i < size; i += stride) {
        asm volatile("" : : "r" (p[i]) : "memory");
    }
}

// 适配不同架构的缓存刷新
#if defined(__riscv_rv64)
    // RISC-V: 无法在用户态可靠地flush cache
    // 使用memory fence作为替代
    static void flush_cache(volatile void *ptr) {
        (void)ptr;
        asm volatile("fence" ::: "memory");
    }
#else
    // x86: 使用clflushopt
    static void flush_cache(volatile void *ptr) {
        asm volatile("clflushopt (%0)" :: "r" (ptr));
    }
#endif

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

static Statistics calculate_stats(u64 *data, size_t n) {
    Statistics s = {0};
    if (n == 0) return s;
    
    // 计算均值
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
    
    // 计算标准差
    double variance_sum = 0;
    for (size_t i = 0; i < n; i++) {
        double diff = data[i] - s.mean;
        variance_sum += diff * diff;
    }
    s.stddev = variance_sum / n;
    
    return s;
}

// ============================================================================
// 实验1: 基础时序测量
// ============================================================================

int experiment_timing_baseline(void) {
    printf("=== 实验1: 基础时序测量 ===\n");
    printf("目标: 测量基本内存访问时间，建立基线\n\n");
    
    // 分配测试内存
    size_t test_size = 4096 * 10; // 40KB
    void *test_mem = mmap(NULL, test_size, 
                         PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (test_mem == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    
    // 预热
    memset(test_mem, 0xAA, test_size);
    mb();
    
    // 测量多次访问同一地址 (L1缓存命中)
    u64 hits[100];
    for (int i = 0; i < 100; i++) {
        u64 start = get_cycles();
        volatile char c = *((volatile char *)test_mem);
        u64 end = get_cycles();
        hits[i] = end - start;
    }
    
    Statistics hit_stats = calculate_stats(hits, 100);
    printf("L1访问时间 (cycles): mean=%.2f, stddev=%.2f, min=%.2f, max=%.2f\n",
           hit_stats.mean, hit_stats.stddev, hit_stats.min, hit_stats.max);
    
    // 测量跨cache line访问 (L1 miss, L2 hit)
    u64 stride_hits[100];
    for (int i = 0; i < 100; i++) {
        // 访问间隔64字节 (一个cache line)
        u64 start = get_cycles();
        volatile char c = *((volatile char *)test_mem + (i * 64));
        u64 end = get_cycles();
        stride_hits[i] = end - start;
    }
    
    Statistics stride_stats = calculate_stats(stride_hits, 100);
    printf("跨Cache Line (64B间隔) (cycles): mean=%.2f, stddev=%.2f\n",
           stride_stats.mean, stride_stats.stddev);
    
    munmap(test_mem, test_size);
    
    printf("\n分析: 如果两种访问时间差异显著，可能存在时序侧信道\n");
    printf("     预期: L1访问 ~4-8 cycles, L2访问 ~10-20 cycles\n\n");
    
    return 0;
}

// ============================================================================
// 实验2: 分支预测时序分析
// ============================================================================

// 可预测的分支模式
static int predictable_pattern[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

// 不可预测的分支模式 (使用哈希生成伪随机)
static int get_unpredictable(int index) {
    // 简单的哈希函数，生成看起来随机的模式
    int x = index * 1103515245 + 12345;
    return (x >> 16) & 1;
}

int experiment_branch_prediction(void) {
    printf("=== 实验2: 分支预测时序分析 ===\n");
    printf("目标: 检测分支预测是否会导致时序差异\n\n");
    
    // 创建分支目标数组
    u64 array1[256], array2[256];
    size_t array_size = ARRAY_SIZE(array1);
    
    // 初始化
    for (size_t i = 0; i < array_size; i++) {
        array1[i] = 0;
        array2[i] = 0;
    }
    
    // 确保数组在内存中
    mb();
    
    // 实验A: 固定模式 (高度可预测)
    u64 predictable_times[1000];
    for (int iter = 0; iter < 1000; iter++) {
        u64 start = get_cycles();
        
        for (int i = 0; i < array_size; i += 16) {
            // 总是访问array1
            if (predictable_pattern[i % 10]) {
                array1[i]++;
            } else {
                array1[i] = array1[i] + 1;
            }
        }
        
        u64 end = get_cycles();
        predictable_times[iter] = end - start;
    }
    
    Statistics pred_stats = calculate_stats(predictable_times, 1000);
    printf("可预测分支模式 (cycles): mean=%.2f, stddev=%.2f\n",
           pred_stats.mean, pred_stats.stddev);
    
    // 实验B: 不可预测模式
    u64 unpredictable_times[1000];
    for (int iter = 0; iter < 1000; iter++) {
        u64 start = get_cycles();
        
        for (int i = 0; i < array_size; i += 16) {
            // 不可预测的访问模式
            int idx = i + (get_unpredictable(iter * i) * 64);
            if (idx < array_size) {
                array1[idx]++;
            }
        }
        
        u64 end = get_cycles();
        unpredictable_times[iter] = end - start;
    }
    
    Statistics unpred_stats = calculate_stats(unpredictable_times, 1000);
    printf("不可预测分支模式 (cycles): mean=%.2f, stddev=%.2f\n",
           unpred_stats.mean, unpred_stats.stddev);
    
    double diff = unpred_stats.mean - pred_stats.mean;
    printf("\n时间差异: %.2f cycles\n", diff);
    
    if (diff > 10) {
        printf("警告: 检测到显著的分支预测差异，可能存在侧信道风险\n");
    } else {
        printf("分支预测差异在正常范围内\n");
    }
    
    printf("\n");
    return 0;
}

// ============================================================================
// 实验3: RAS (Return Address Stack) 行为分析
// ============================================================================

// 声明外部函数以避免编译器优化
extern void *実験_関数_1(void);
extern void *実験_関数_2(void);
extern void *実験_関数_3(void);

// 简单的链式调用
void *test_ras_1(void) { return __builtin_return_address(0); }
void *test_ras_2(void) { return test_ras_1(); }
void *test_ras_3(void) { return test_ras_2(); }
void *test_ras_4(void) { return test_ras_3(); }
void *test_ras_5(void) { return test_ras_4(); }

int experiment_ras_behavior(void) {
    printf("=== 实验3: RAS行为分析 ===\n");
    printf("目标: 分析RISC-V的Return Address Stack行为\n\n");
    
    // 实验A: 正常调用模式
    u64 normal_times[1000];
    for (int i = 0; i < 1000; i++) {
        u64 start = get_cycles();
        void *ret_addr = test_ras_3(); // 3层调用
        u64 end = get_cycles();
        (void)ret_addr; // 防止优化
        normal_times[i] = end - start;
    }
    
    Statistics normal_stats = calculate_stats(normal_times, 1000);
    printf("正常调用 (3层深度) (cycles): mean=%.2f, stddev=%.2f\n",
           normal_stats.mean, normal_stats.stddev);
    
    // 实验B: 深度调用模式 (测试RAS容量)
    u64 deep_times[1000];
    for (int i = 0; i < 1000; i++) {
        u64 start = get_cycles();
        void *ret_addr = test_ras_5(); // 5层调用
        u64 end = get_cycles();
        (void)ret_addr;
        deep_times[i] = end - start;
    }
    
    Statistics deep_stats = calculate_stats(deep_times, 1000);
    printf("深度调用 (5层深度) (cycles): mean=%.2f, stddev=%.2f\n",
           deep_stats.mean, deep_stats.stddev);
    
    double diff = deep_stats.mean - normal_stats.mean;
    printf("\n深度差异: %.2f cycles\n", diff);
    
    if (diff > 5) {
        printf("注意: 深度调用导致延迟增加，可能反映RAS行为\n");
        printf("     建议: 测试更大深度以确定RAS容量\n");
    } else {
        printf("深度对调用时间影响较小\n");
    }
    
    printf("\n");
    return 0;
}

// ============================================================================
// 实验4: 内存访问模式侧信道
// ============================================================================

#define SECRET_SIZE 16
#define PROBE_SIZE 256

int experiment_memory_side_channel(void) {
    printf("=== 实验4: 内存访问模式侧信道 ===\n");
    printf("目标: 检测是否可以通过时序区分不同的访问模式\n\n");
    
    // 分配"秘密"数据
    u8 *secret = mmap(NULL, SECRET_SIZE * 4096,
                      PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (secret == MAP_FAILED) {
        perror("mmap secret");
        return 1;
    }
    
    // 分配探针数组
    u8 *probes = mmap(NULL, PROBE_SIZE * 4096,
                      PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (probes == MAP_FAILED) {
        perror("mmap probes");
        munmap(secret, SECRET_SIZE * 4096);
        return 1;
    }
    
    // 初始化
    memset(secret, 0x42, SECRET_SIZE * 4096);
    memset(probes, 0x00, PROBE_SIZE * 4096);
    mb();
    
    // 预热探针
    for (int i = 0; i < PROBE_SIZE; i++) {
        probes[i * 4096] = 1;
    }
    
    // 实验A: 总是访问同一cache line
    u64 same_line_times[1000];
    for (int iter = 0; iter < 1000; iter++) {
        u64 start = get_cycles();
        for (int i = 0; i < SECRET_SIZE; i++) {
            // 总是访问第0个cache line
            volatile u8 c = secret[0];
            (void)c;
        }
        u64 end = get_cycles();
        same_line_times[iter] = end - start;
    }
    
    Statistics same_stats = calculate_stats(same_line_times, 1000);
    printf("固定访问模式 (cycles): mean=%.2f, stddev=%.2f\n",
           same_stats.mean, same_stats.stddev);
    
    // 实验B: 分散访问不同cache line
    u64 diff_line_times[1000];
    for (int iter = 0; iter < 1000; iter++) {
        u64 start = get_cycles();
        for (int i = 0; i < SECRET_SIZE; i++) {
            // 每个secret byte在不同cache line
            volatile u8 c = secret[i * 4096];
            (void)c;
        }
        u64 end = get_cycles();
        diff_line_times[iter] = end - start;
    }
    
    Statistics diff_stats = calculate_stats(diff_line_times, 1000);
    printf("分散访问模式 (cycles): mean=%.2f, stddev=%.2f\n",
           diff_stats.mean, diff_stats.stddev);
    
    double timing_diff = diff_stats.mean - same_stats.mean;
    printf("\n时序差异: %.2f cycles\n", timing_diff);
    
    if (timing_diff > 100) {
        printf("警告: 检测到显著的时序差异\n");
        printf("     这表明缓存行为可能泄漏访问模式信息\n");
    } else {
        printf("访问模式时序差异在正常范围内\n");
    }
    
    munmap(secret, SECRET_SIZE * 4096);
    munmap(probes, PROBE_SIZE * 4096);
    
    printf("\n");
    return 0;
}

// ============================================================================
// 主程序
// ============================================================================

void print_system_info(void) {
    printf("=== 系统信息 ===\n");
#if defined(__riscv)
    printf("架构: RISC-V\n");
    printf("ABI: %s\n", __riscv_xlen == 64 ? "lp64" : "ilp32");
#else
    printf("架构: x86/x86_64\n");
#endif
    printf("编译时间: %s %s\n", __DATE__, __TIME__);
    printf("\n");
}

int main(int argc, char *argv[]) {
    print_system_info();
    
    printf("RISC-V 微架构时序研究框架\n");
    printf("=========================\n");
    printf("此程序用于研究时序侧信道和微架构行为\n");
    printf("目的: 评估RISC-V架构的安全特性\n");
    printf("注意: 所有实验仅在用户态进行，不涉及内核\n\n");
    
    int opt;
    int run_all = 1;
    int run_timing = 0;
    int run_branch = 0;
    int run_ras = 0;
    int run_memory = 0;
    
    while ((opt = getopt(argc, argv, "tbrmah")) != -1) {
        switch (opt) {
            case 't': run_timing = 1; run_all = 0; break;
            case 'b': run_branch = 1; run_all = 0; break;
            case 'r': run_ras = 1; run_all = 0; break;
            case 'm': run_memory = 1; run_all = 0; break;
            case 'a': run_all = 1; break;
            case 'h':
            default:
                printf("用法: %s [选项]\n", argv[0]);
                printf("选项:\n");
                printf("  -t  运行基础时序测量\n");
                printf("  -b  运行分支预测分析\n");
                printf("  -r  运行RAS行为分析\n");
                printf("  -m  运行内存侧信道分析\n");
                printf("  -a  运行所有实验\n");
                printf("  -h  显示此帮助\n");
                return 0;
        }
    }
    
    if (run_all || run_timing) {
        if (experiment_timing_baseline() != 0) {
            return 1;
        }
    }
    
    if (run_all || run_branch) {
        if (experiment_branch_prediction() != 0) {
            return 1;
        }
    }
    
    if (run_all || run_ras) {
        if (experiment_ras_behavior() != 0) {
            return 1;
        }
    }
    
    if (run_all || run_memory) {
        if (experiment_memory_side_channel() != 0) {
            return 1;
        }
    }
    
    printf("=== 研究完成 ===\n");
    printf("结果分析:\n");
    printf("1. 基础时序: 提供L1/L2访问基线数据\n");
    printf("2. 分支预测: 评估预测错误的影响\n");
    printf("3. RAS行为: 分析返回地址栈特性\n");
    printf("4. 内存侧信道: 检测潜在的缓存时序差异\n\n");
    printf("建议: 对比不同架构的测量结果，分析安全差异\n");
    
    return 0;
}
