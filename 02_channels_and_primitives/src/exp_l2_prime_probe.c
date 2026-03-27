#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "cache_ops_abi.h"
#include "timer_backend.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

/* 备注：统计逻辑后续确实可以再抽到公共头/源文件里；本轮先保留在本文件，原因是当前 p90/p99/slow-ratio
 * 这些统计只在 L2 PP 主程序里直接使用，先把实验逻辑稳定下来，再统一抽公共统计层更安全。 */

/*
 * 设计原理：这是一个共享 L2 上的 Prime+Probe 正控。attacker 先把自己选择的 same-set
 * 攻击集合 A prime 进 L2，再由 victim 在另一颗核上访问同一组(set)的替代集合 B，
 * 最后 attacker 重新 probe A 中某一条线的访问延迟。如果 victim 确实把 A 的行挤出，
 * probe 就会变慢；如果 victim 没插入同组行，probe 维持较快。
 *
 * 执行流程：
 *   1) 申请并验证 2 MiB 级 backing（THP 或 HugeTLB）；
 *   2) 按固定 stride 构造同一 L2 set 的 16 条攻击线 A，以及另一组同 set 的 16 条替代线 B；
 *   3) 绑定 attacker/victim 到不同 CPU；
 *   4) 每轮先 touch B 再 touch A，以固定 A 在 FIFO/LRU 队列里的顺序；
 *   5) 做 prep（cacheops/fence/fence.i/icache.iva/dcache.cval1 等）；
 *   6) victim 可选地在另一核 touch B 的前 victim_lines 条；
 *   7) attacker 对 A[probe_slot] 做 timed load，统计 control/victim 两组样本。
 */
/*
 * 这里顺手回答一个常见疑问：为什么写成 (21 << 26) 最终表示 2 MiB？
 *
 * 这些宏是 mmap 标志位，不是容量。MAP_HUGETLB=0x40000 只是“使用 hugetlb 映射”的位标志，
 * 与 1 MiB/2 MiB 大小无关。MAP_HUGE_SHIFT=26 表示“hugepage 大小编码”在 mmap flags 里的
 * 起始 bit 位置；MAP_HUGE_2MB = (21 << MAP_HUGE_SHIFT) 表示 hugepage 大小取 2^21 = 2 MiB。
 * HugeTLB 路径里 mmap(...|MAP_HUGETLB|MAP_HUGE_2MB, ...) 会向内核请求一块显式 2 MiB hugepage。
 * THP 路径不使用这些 flags，而是先分配普通匿名页，再用 madvise(MADV_HUGEPAGE) 提示内核尽量
 * 将对应窗口折叠成 2 MiB 透明大页。
 */
#ifndef MAP_HUGETLB
#define MAP_HUGETLB 0x40000
#endif
#ifndef MAP_HUGE_SHIFT
#define MAP_HUGE_SHIFT 26
#endif
#ifndef MAP_HUGE_2MB
#define MAP_HUGE_2MB (21 << MAP_HUGE_SHIFT)
#endif
#ifndef MADV_HUGEPAGE
#define MADV_HUGEPAGE 14
#endif

#if defined(L2PP_ALLOC_THP) == defined(L2PP_ALLOC_HUGETLB)
#error "Select exactly one allocator mode: L2PP_ALLOC_THP or L2PP_ALLOC_HUGETLB"
#endif

/*
 * 这里建模的是“共享 L2 数据侧可观察集合”。在 C910 上，L1 I-cache 和 L1 D-cache 是分开的，
 * 但它们后面共享同一个统一(unified)的 L2；因此本实验通过 load 访问观察的是共享 L2 中的数据线
 * 是否被另一核访问挤出，而不是在问 L1 I/D 是否物理合并。
 *
 * THP_MAP_SIZE 取 4 MiB（2 * HUGEPAGE_SIZE）是为了先申请一块足够大的匿名区，再在其中裁出一个
 * 2 MiB 对齐窗口给 THP；这样即使 mmap 返回地址本身不是 2 MiB 对齐，也能从中找到对齐的 2 MiB 子窗。
 * ALT_SET_OFFSET=L2_NUM_WAYS 表示“同一 set 的第二组 16 条线”起点：A 组用 0..15 个 congruent line，
 * B 组用 16..31 个 congruent line，它们仍映射到同一 set，但位于 2 MiB 窗口的后半批候选线上。
 */
#define CACHE_LINE_SIZE    64u
#define L2_NUM_SETS        1024u
#define L2_NUM_WAYS        16u
#define L2_SET_STRIDE      (L2_NUM_SETS * CACHE_LINE_SIZE)   /* 64 KiB */
#define HUGEPAGE_SIZE      (2u * 1024u * 1024u)
#define THP_MAP_SIZE       (2u * HUGEPAGE_SIZE)
#define MAX_SET_CANDIDATES (HUGEPAGE_SIZE / L2_SET_STRIDE)   /* 32 */
#define ALT_SET_OFFSET     L2_NUM_WAYS                       /* second half of the 2 MiB window */

#define DEFAULT_ROUNDS        400
#define DEFAULT_SET_INDEX     0
#define DEFAULT_VICTIM_LINES  1
#define DEFAULT_ATTACKER_CPU  0
#define DEFAULT_VICTIM_CPU    1
#define DEFAULT_PROBE_SLOT    0
#define DEFAULT_WARMUP_ROUNDS 32

#if defined(L2PP_ALLOC_THP)
#define ALLOC_MODE_NAME "THP"
#else
#define ALLOC_MODE_NAME "HugeTLB"
#endif

static volatile uint64_t g_sink;

/*
 * 定义 enum 的目的是把“准备阶段”的多种实现统一成一个可切换参数，而不是把分支散落在主流程。
 * 这样 main/run_phase/apply_prep_mode/selftest 都可以共享同一套 mode；即便其中大多数 mode 可由
 * 用户态直接执行，也仍然需要一个统一枚举来做参数解析、能力自测、日志打印和结果比较。
 */
enum prep_mode {
    PREP_CACHEOPS_CIALL = 0,
    PREP_FENCE_ONLY,
    PREP_FENCE_I_ONLY,
    PREP_ICACHE_IVA,
    PREP_DCACHE_CVAL1,
    PREP_DCACHE_CIVA,
};

struct exp_cfg {
    int rounds;
    int set_index;
    int victim_lines;
    int attacker_cpu;
    int victim_cpu;
    int probe_slot;
    int warmup_rounds;
    int have_timer_backend;
    enum timer_backend timer_backend;
    int have_prep_mode;
    enum prep_mode prep_mode;
};

/*
 * mapping 保存“本次实验真正使用的映射窗口”：map_base/map_len 记录原始 mmap 区域，window/window_len
 * 记录其中真正拿来布置 congruent lines 的 2 MiB 窗口。hugepage_info 则保存从 /proc/self/smaps 读出的
 * 佐证信息（KernelPageSize/MMUPageSize/AnonHugePages/VmFlags），用于回答“这块映射是否真的落成了 2 MiB backing”。
 * 读取这些字段只是在读当前进程自己的 /proc/self/smaps，一般不需要 sudo/root。
 */
struct hugepage_info {
    size_t size_kb;
    size_t kernel_page_kb;
    size_t mmu_page_kb;
    size_t anon_huge_kb;
    char vmflags[128];
    int found;
};

struct mapping {
    uint8_t *map_base;
    size_t map_len;
    uint8_t *window;
    size_t window_len;
    struct hugepage_info info;
};

/* p90/p99 分别是 90/99 分位数：90%/99% 的样本不超过该值。它们比单看 mean/median 更能反映
 * 尾部噪声和偶发抖动，适合区分“整体分离很好但偶尔有长尾”与“整体本身就混在一起”的情况。 */
struct stats {
    uint64_t min;
    uint64_t max;
    double mean;
    uint64_t median;
    uint64_t p90;
    uint64_t p99;
    int slow_count;
};

/* 补充：L2 这里按 1 MiB / 16-way / 1024-set / 64B line 建模。attacker 和 victim 访问的是同一 set 的两组
 * 不同 congruent lines：A=attacker_lines[0..15]，B=alt_lines[0..15]。control 样本时 victim 不插入 B；victim 样本时
 * victim 在另一核插入 B 的前 victim_lines 条，因此对比的核心就是“同一 set 是否被另一核访问扰动”。 */
/* victim_ctx 用来把 victim 线程需要的同步原语和运行参数打包到一起：
 * go_barrier/done_barrier 控制每轮何时开始/结束，do_victim 控制本轮是否真正插入 victim，
 * victim_lines/victim_line_count 指出要访问哪些 same-set 行，victim_cpu 指定绑定 CPU。 */
struct victim_ctx {
    pthread_barrier_t go_barrier;
    pthread_barrier_t done_barrier;
    volatile int stop;
    volatile int do_victim;
    volatile uint8_t **victim_lines;
    int victim_line_count;
    int victim_cpu;
};

static void usage(const char *prog)
{
    fprintf(stderr,
            "Usage: %s [rounds] [set_index] [victim_lines] [attacker_cpu] [victim_cpu] [probe_slot] [timer_backend] [prep_mode]\n"
            "\n"
            "Defaults:\n"
            "  rounds       = %d\n"
            "  set_index    = %d   (0..1023)\n"
            "  victim_lines = %d   (1..16 insertions from the alternate congruent set)\n"
            "  attacker_cpu = %d\n"
            "  victim_cpu   = %d\n"
            "  probe_slot   = %d   (0 probes the oldest primed line)\n"
            "  timer_backend= auto (auto|rdcycle|perf|rdtime|clock)\n"
            "  prep_mode   = cacheops (cacheops|fence|fence_i|icache_iva|dcache_cval1|dcache_civa)\n"
            "\n"
            "This binary is the %s-backed L2 Prime+Probe variant.\n"
            "Per round the attacker first fills an alternate 16-line congruent set B,\n"
            "then fills attack set A, so all A insertions are guaranteed misses and the\n"
            "FIFO order of A is known. The victim then inserts 1..16 lines from B on a\n"
            "different core. probe_slot 0..victim_lines-1 should become the slow lines\n"
            "if shared-L2 Prime+Probe works.\n"
            "\n"
            "prep_mode selects how the attacker prepares before the victim/probe step.\n"
            "cacheops uses /dev/cache_ops + DCACHE.CIALL; the others avoid cache_ops and\n"
            "instead use user-space fences or direct T-Head cache instructions.\n",
            prog,
            DEFAULT_ROUNDS,
            DEFAULT_SET_INDEX,
            DEFAULT_VICTIM_LINES,
            DEFAULT_ATTACKER_CPU,
            DEFAULT_VICTIM_CPU,
            DEFAULT_PROBE_SLOT,
            ALLOC_MODE_NAME);
}

/* parse_int_arg 用 strtol 把字符串安全解析成 int，并检查：
 *   1) 是否完全消费整个字符串；2) errno 是否溢出；3) 是否落在 INT_MIN..INT_MAX。
 * 例如 "123"->123、"0x10"->16；而 "12abc"、空串、超过 int 范围都会返回失败。 */
static int parse_int_arg(const char *s, int *out)
{
    char *end = NULL;
    long v;

    if (!s || !out)
        return -1;
    errno = 0;
    v = strtol(s, &end, 0);
    if (errno != 0 || !end || *end != '\0')
        return -1;
    if (v < INT_MIN || v > INT_MAX)
        return -1;
    *out = (int)v;
    return 0;
}

static int parse_timer_backend_arg(const char *s, int *have_backend,
                                   enum timer_backend *backend)
{
    if (!s || !have_backend || !backend)
        return -1;
    // auto 表示“命令行不强制指定后端”，后面由 timer_init() 按优先顺序自动选择当前可用 timer。
    if (strcmp(s, "auto") == 0) {
        *have_backend = 0;
        return 0;
    }
    if (strcmp(s, "rdcycle") == 0) {
        *have_backend = 1;
        *backend = TIMER_RDCYCLE;
        return 0;
    }
    if (strcmp(s, "rdinstret") == 0) {
        *have_backend = 1;
        *backend = TIMER_RDINSTRET;
        return 0;
    }
    if (strcmp(s, "perf") == 0 || strcmp(s, "perf_cycles") == 0) {
        *have_backend = 1;
        *backend = TIMER_PERF_CYCLES;
        return 0;
    }
    if (strcmp(s, "rdtime") == 0) {
        *have_backend = 1;
        *backend = TIMER_RDTIME;
        return 0;
    }
    if (strcmp(s, "clock") == 0 || strcmp(s, "clock_raw") == 0) {
        *have_backend = 1;
        *backend = TIMER_CLOCK_MONO_RAW;
        return 0;
    }
    return -1;
}

static int parse_prep_mode_arg(const char *s, int *have_mode, enum prep_mode *mode)
{
    if (!s || !have_mode || !mode)
        return -1;
    if (strcmp(s, "auto") == 0) {
        *have_mode = 0;
        return 0;
    }
    *have_mode = 1;
    if (strcmp(s, "cacheops") == 0) {
        *mode = PREP_CACHEOPS_CIALL;
        return 0;
    }
    if (strcmp(s, "fence") == 0) {
        *mode = PREP_FENCE_ONLY;
        return 0;
    }
    if (strcmp(s, "fence_i") == 0) {
        *mode = PREP_FENCE_I_ONLY;
        return 0;
    }
    if (strcmp(s, "icache_iva") == 0) {
        *mode = PREP_ICACHE_IVA;
        return 0;
    }
    if (strcmp(s, "dcache_cval1") == 0) {
        *mode = PREP_DCACHE_CVAL1;
        return 0;
    }
    if (strcmp(s, "dcache_civa") == 0) {
        *mode = PREP_DCACHE_CIVA;
        return 0;
    }
    return -1;
}

static const char *prep_mode_name(enum prep_mode mode)
{
    switch (mode) {
    case PREP_CACHEOPS_CIALL: return "cacheops_ciall";
    case PREP_FENCE_ONLY: return "fence";
    case PREP_FENCE_I_ONLY: return "fence_i";
    case PREP_ICACHE_IVA: return "icache_iva";
    case PREP_DCACHE_CVAL1: return "dcache_cval1";
    case PREP_DCACHE_CIVA: return "dcache_civa";
    default: return "unknown";
    }
}

static int bind_to_cpu(int cpu)
{
    cpu_set_t set;

    if (cpu < 0)
        return -1;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    return sched_setaffinity(0, sizeof(set), &set);
}

static int open_cache_ops(void)
{
    return open("/dev/cache_ops", O_RDWR);
}

/* 这个函数只在 prep_mode=cacheops 时使用，对应“历史基线/正控”：通过 /dev/cache_ops 的
 * DCACHE.CIALL 清空本地 L1 D-cache，再做 L2 PP。后续 fence/fence.i/icache.iva 等 no-cacheops 模式
 * 都不会走到这里。 */
static int flush_local_l1_dcache(int cache_fd)
{
    if (cache_fd < 0)
        return -1;
    return ioctl(cache_fd, CACHE_OP_DCACHE_CIALL, 0);
}

#ifdef __riscv
static inline void user_dcache_cval1(void *addr)
{
    register uintptr_t a0 asm("a0") = (uintptr_t)addr;
    asm volatile(".word 0x0245000b" : : "r"(a0) : "memory");
}

static inline void user_dcache_civa(void *addr)
{
    register uintptr_t a0 asm("a0") = (uintptr_t)addr;
    asm volatile(".word 0x0275000b" : : "r"(a0) : "memory");
}

static inline void user_icache_iva(void *addr)
{
    register uintptr_t a0 asm("a0") = (uintptr_t)addr;
    asm volatile(".word 0x0305000b" : : "r"(a0) : "memory");
}
#else
static inline void user_dcache_cval1(void *addr) { (void)addr; }
static inline void user_dcache_civa(void *addr) { (void)addr; }
static inline void user_icache_iva(void *addr) { (void)addr; }
#endif

#ifdef __riscv
static inline void user_fence_rw_rw(void)
{
    asm volatile("fence rw,rw" ::: "memory");
}

static inline void user_fence_i(void)
{
    asm volatile("fence.i" ::: "memory");
}
#else
static inline void user_fence_rw_rw(void) {}
static inline void user_fence_i(void) {}
#endif

static int prep_mode_needs_cacheops(enum prep_mode mode)
{
    return mode == PREP_CACHEOPS_CIALL;
}

/* 这些全局量专门服务于“用户态直接执行 cache op 指令”的容错：某些平台/地址/权限组合下，
 * icache.iva/dcache.cval1/dcache.civa 可能触发 SIGILL 或 SIGSEGV。g_cacheop_jmp 保存回跳点，
 * g_cacheop_signal 记录实际收到的信号，fault handler 在出错时 longjmp 回调用点，从而把“进程崩溃”
 * 变成“本次自测/本轮 prep 失败”。 */
static sigjmp_buf g_cacheop_jmp;
static volatile sig_atomic_t g_cacheop_signal;

static void cacheop_fault_handler(int sig)
{
    g_cacheop_signal = sig;
    siglongjmp(g_cacheop_jmp, 1);
}

/* run_direct_cacheop_safely 的逻辑是：临时安装 SIGILL/SIGSEGV handler -> sigsetjmp 设回跳点 ->
 * 尝试执行用户态 cache 指令 -> 若成功则返回 0，若 trap 则由 handler longjmp 回来并返回失败。
 * 之所以不能直接裸执行，是因为一旦指令在当前环境下非法，整个进程会被信号杀掉；实验代码需要把
 * “指令不可用”当成普通运行时分支处理，而不是直接崩溃。 */
static int run_direct_cacheop_safely(enum prep_mode mode, void *addr, int *sig_out)
{
#ifndef __riscv
    (void)mode;
    (void)addr;
    if (sig_out)
        *sig_out = SIGILL;
    errno = ENOTSUP;
    return -1;
#else
    struct sigaction sa, old_ill, old_segv;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = cacheop_fault_handler;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGILL, &sa, &old_ill) != 0)
        return -1;
    if (sigaction(SIGSEGV, &sa, &old_segv) != 0) {
        sigaction(SIGILL, &old_ill, NULL);
        return -1;
    }

    // 先清零是为了区分“这次探测没有触发任何信号”和“沿用上一次残留信号值”。
    g_cacheop_signal = 0;
    // sigsetjmp 负责保存当前位置和信号屏蔽状态；若后面执行的 cache 指令触发 SIGILL/SIGSEGV，handler 会用 siglongjmp 跳回这里。
    if (sigsetjmp(g_cacheop_jmp, 1) == 0) {
        switch (mode) {
        case PREP_ICACHE_IVA:
            user_icache_iva(addr);
            user_fence_i();
            break;
        case PREP_DCACHE_CVAL1:
            user_dcache_cval1(addr);
            break;
        case PREP_DCACHE_CIVA:
            user_dcache_civa(addr);
            break;
        default:
            break;
        }
        // 这里是在“成功路径”上恢复旧 handler，并把 sig_out 记为 0，表示本次 direct cache op 没有触发异常。
        sigaction(SIGILL, &old_ill, NULL);
        sigaction(SIGSEGV, &old_segv, NULL);
        if (sig_out)
            *sig_out = 0;
        return 0;
    }

    sigaction(SIGILL, &old_ill, NULL);
    sigaction(SIGSEGV, &old_segv, NULL);
    if (sig_out)
        *sig_out = g_cacheop_signal;
    errno = (g_cacheop_signal == SIGILL) ? EPERM : EFAULT;
    return -1;
#endif
}

static int apply_prep_mode(enum prep_mode mode,
                           int cache_fd,
                           volatile uint8_t *probe_addr,
                           void *icode_addr)
{
    switch (mode) {
    case PREP_CACHEOPS_CIALL:
        return flush_local_l1_dcache(cache_fd);
    case PREP_FENCE_ONLY:
        user_fence_rw_rw();
        return 0;
    case PREP_FENCE_I_ONLY:
        user_fence_rw_rw();
        user_fence_i();
        return 0;
    case PREP_ICACHE_IVA:
        return run_direct_cacheop_safely(mode, icode_addr, NULL);
    case PREP_DCACHE_CVAL1:
    case PREP_DCACHE_CIVA:
        return run_direct_cacheop_safely(mode, (void *)probe_addr, NULL);
    default:
        errno = EINVAL;
        return -1;
    }
}

/* prep_mode_selftest 用于在正式跑样本前先验证当前 prep_mode 是否可用。
 * - cacheops/fence/fence_i 不需要额外自测，直接返回成功；
 * - icache.iva 用 icode_addr（这里传的是一个可执行代码地址）做一次试执行；
 * - dcache.* 用 probe_addr（这里传的是真正要 probe 的数据地址）做一次试执行。
 * 这样能在开跑前尽早发现 SIGILL/SIGSEGV，而不是样本跑一半才崩。 */
static int prep_mode_selftest(enum prep_mode mode,
                              volatile uint8_t *probe_addr,
                              void *icode_addr,
                              int *sig_out)
{
    if (mode == PREP_CACHEOPS_CIALL || mode == PREP_FENCE_ONLY || mode == PREP_FENCE_I_ONLY) {
        if (sig_out)
            *sig_out = 0;
        return 0;
    }
    if (mode == PREP_ICACHE_IVA)
        return run_direct_cacheop_safely(mode, icode_addr, sig_out);
    return run_direct_cacheop_safely(mode, (void *)probe_addr, sig_out);
}

/* touch_window_write 的作用是“把映射真正触页并写脏一遍”：先按页触发实际分配，再按 cache line 写入，
 * 促使匿名页真正落地，也给 THP 折叠创造条件。verify_mapping_huge() 和 alloc_mapping() 都会用到它。 */
static void touch_window_write(volatile uint8_t *buf, size_t size)
{
    for (size_t off = 0; off < size; off += 4096)
        buf[off] = (uint8_t)(off >> 12);
    for (size_t off = 0; off < size; off += CACHE_LINE_SIZE)
        buf[off] ^= (uint8_t)(off >> 6);
}

/* calibrate_timer_overhead 用来估算“连续两次 timer_read() 本身的最小开销”，后面 timed_load() 会把
 * 这个固定开销减掉，使样本更接近真正的 load 延迟。它不是数学上绝对必须，但在比较短路径（尤其 rdtime）
 * 时能明显减少计时器自身成本对样本的污染。 */
static uint64_t calibrate_timer_overhead(const struct timer_ctx *timer)
{
    uint64_t best = UINT64_MAX;

    for (int i = 0; i < 10000; i++) {
        uint64_t t0 = timer_read(timer);
        uint64_t t1 = timer_read(timer);
        uint64_t delta = (t1 >= t0) ? (t1 - t0) : 0;
        if (delta < best)
            best = delta;
    }
    return (best == UINT64_MAX) ? 0 : best;
}

/* overhead 是前面 calibrate_timer_overhead() 测得的“空读计时器”成本。timed_load() 先读 t0/t1 求出
 * 总 delta，再减去 overhead，避免把 timer_read() 自身的固定代价误当成 cache miss 代价。 */
static inline uint64_t timed_load(const struct timer_ctx *timer,
                                  volatile uint8_t *addr,
                                  uint64_t overhead)
{
    uint64_t t0 = timer_read(timer);
    uint64_t value = addr[0];
    uint64_t t1 = timer_read(timer);
    uint64_t delta = (t1 >= t0) ? (t1 - t0) : 0;

    g_sink += value;
    return (delta > overhead) ? (delta - overhead) : 0;
}

/* touch_line_set 用于按给定顺序逐条 touch 一个 congruent line 集合。它既可实现 prime（把 A 或 B 装入），
 * 也可实现 victim 插入。对本实验来说，访问顺序本身很重要，因为它决定了 A 组 16 条线在替换队列中的次序。 */
static void touch_line_set(volatile uint8_t *const *lines, int line_count)
{
    for (int i = 0; i < line_count; i++)
        g_sink += lines[i][0];
}

/* is_vma_header 用来识别 /proc/self/smaps 中每个 VMA 段头的 "start-end" 行。识别成功时还会把
 * 起止地址解析出来，供 read_smaps_info() 判断“当前正在读的这一段是不是包含目标地址的 VMA”。 */
static int is_vma_header(const char *line, uintptr_t *start_out, uintptr_t *end_out)
{
    unsigned long long start = 0;
    unsigned long long end = 0;

    if (!line)
        return 0;
    if (sscanf(line, "%llx-%llx", &start, &end) == 2) {
        if (start_out)
            *start_out = (uintptr_t)start;
        if (end_out)
            *end_out = (uintptr_t)end;
        return 1;
    }
    return 0;
}

/* parse_kb_field 负责解析 smaps 某一行里的 kB 数值，例如 "KernelPageSize: 2048 kB"。
 * read_smaps_info() 用它统一提取 Size/KernelPageSize/MMUPageSize/AnonHugePages。 */
static size_t parse_kb_field(const char *line, const char *fmt)
{
    unsigned long value = 0;

    if (!line || !fmt)
        return 0;
    if (sscanf(line, fmt, &value) == 1)
        return (size_t)value;
    return 0;
}

/* read_smaps_info 读取包含目标地址的 /proc/self/smaps 条目，并提取 Size/KernelPageSize/MMUPageSize/
 * AnonHugePages/VmFlags。它不是“PP 核心逻辑”必需的，但对本实验非常重要，因为它能验证 THP/HugeTLB 是否
 * 真的落成了 2 MiB backing：HugeTLB 通常会看到 2 MiB page size 或 VmFlags 含 ht；THP 会看到 AnonHugePages
 * 接近 2048 kB。 */
static int read_smaps_info(void *addr, struct hugepage_info *info)
{
    FILE *fp;
    char line[256];
    uintptr_t addr_u = (uintptr_t)addr;
    int in_target = 0;

    if (!addr || !info)
        return -1;
    memset(info, 0, sizeof(*info));

    fp = fopen("/proc/self/smaps", "r");
    if (!fp)
        return -1;

    while (fgets(line, sizeof(line), fp)) {
        uintptr_t start = 0;
        uintptr_t end = 0;

        if (is_vma_header(line, &start, &end)) {
            if (in_target)
                break;
            in_target = (start <= addr_u && addr_u < end);
            continue;
        }
        if (!in_target)
            continue;

        if (strncmp(line, "Size:", 5) == 0)
            info->size_kb = parse_kb_field(line, "Size:%lu kB");
        else if (strncmp(line, "KernelPageSize:", 15) == 0)
            info->kernel_page_kb = parse_kb_field(line, "KernelPageSize:%lu kB");
        else if (strncmp(line, "MMUPageSize:", 12) == 0)
            info->mmu_page_kb = parse_kb_field(line, "MMUPageSize:%lu kB");
        else if (strncmp(line, "AnonHugePages:", 14) == 0)
            info->anon_huge_kb = parse_kb_field(line, "AnonHugePages:%lu kB");
        else if (strncmp(line, "VmFlags:", 8) == 0) {
            size_t len = strlen(line);
            if (len > 0 && line[len - 1] == '\n')
                line[len - 1] = '\0';
            snprintf(info->vmflags, sizeof(info->vmflags), "%.*s",
                     (int)sizeof(info->vmflags) - 1, line + 8);
        }
    }

    fclose(fp);
    info->found = in_target;
    return in_target ? 0 : -1;
}

static void free_mapping(struct mapping *m)
{
    if (!m || !m->map_base)
        return;
    munmap(m->map_base, m->map_len);
    memset(m, 0, sizeof(*m));
}

/* verify_mapping_huge 会反复读 smaps，并在每次失败后 touch 一遍窗口、sleep 20ms 再重试。
 * 目的不是构造信道，而是等待 THP 折叠/确认 HugeTLB 状态，最终判断本次映射是否真的达到了 2 MiB backing。 */
static int verify_mapping_huge(struct mapping *m)
{
    struct timespec ts = { .tv_sec = 0, .tv_nsec = 20 * 1000 * 1000 };

    if (!m || !m->window)
        return -1;

    for (int attempt = 0; attempt < 25; attempt++) {
        if (read_smaps_info(m->window, &m->info) == 0) {
#if defined(L2PP_ALLOC_THP)
            if (m->info.anon_huge_kb >= (HUGEPAGE_SIZE / 1024))
                return 0;
#else
            if (m->info.kernel_page_kb >= (HUGEPAGE_SIZE / 1024) ||
                m->info.mmu_page_kb >= (HUGEPAGE_SIZE / 1024) ||
                strstr(m->info.vmflags, " ht") != NULL)
                return 0;
#endif
        }

        touch_window_write(m->window, m->window_len);
        nanosleep(&ts, NULL);
    }
    return -1;
}

static int alloc_mapping(struct mapping *m)
{
    memset(m, 0, sizeof(*m));

#if defined(L2PP_ALLOC_THP)
    {
        void *map = mmap(NULL, THP_MAP_SIZE,
                         PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS,
                         -1, 0);
        uintptr_t base_u;
        uintptr_t aligned_u;

        if (map == MAP_FAILED) {
            fprintf(stderr, "mmap THP region failed: %s\n", strerror(errno));
            return -1;
        }

        base_u = (uintptr_t)map;
        aligned_u = (base_u + HUGEPAGE_SIZE - 1u) & ~(uintptr_t)(HUGEPAGE_SIZE - 1u);

        m->map_base = map;
        m->map_len = THP_MAP_SIZE;
        m->window = (uint8_t *)aligned_u;
        m->window_len = HUGEPAGE_SIZE;

        if (madvise(m->window, m->window_len, MADV_HUGEPAGE) != 0)
            fprintf(stderr, "warning: madvise(MADV_HUGEPAGE) failed: %s\n", strerror(errno));
    }
#else
    {
        void *map = mmap(NULL, HUGEPAGE_SIZE,
                         PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB | MAP_HUGE_2MB,
                         -1, 0);
        if (map == MAP_FAILED) {
            fprintf(stderr,
                    "mmap HugeTLB 2MiB failed: %s\n"
                    "Hint: reserve hugepages first, e.g. echo 4 | sudo tee /proc/sys/vm/nr_hugepages\n",
                    strerror(errno));
            return -1;
        }

        m->map_base = map;
        m->map_len = HUGEPAGE_SIZE;
        m->window = map;
        m->window_len = HUGEPAGE_SIZE;
    }
#endif

    if (mlock(m->window, m->window_len) != 0)
        fprintf(stderr, "warning: mlock failed: %s\n", strerror(errno));

    touch_window_write(m->window, m->window_len);

    if (verify_mapping_huge(m) != 0) {
        fprintf(stderr,
                "%s backing verification failed.\n"
                "  smaps: Size=%zu kB KernelPageSize=%zu kB MMUPageSize=%zu kB "
                "AnonHugePages=%zu kB VmFlags=%s\n",
                ALLOC_MODE_NAME,
                m->info.size_kb,
                m->info.kernel_page_kb,
                m->info.mmu_page_kb,
                m->info.anon_huge_kb,
                m->info.vmflags[0] ? m->info.vmflags : "(none)");
        free_mapping(m);
        return -1;
    }

    return 0;
}

static int cmp_u64(const void *a, const void *b)
{
    const uint64_t va = *(const uint64_t *)a;
    const uint64_t vb = *(const uint64_t *)b;
    if (va < vb)
        return -1;
    if (va > vb)
        return 1;
    return 0;
}

/* percentile_u64 从已排序样本里取指定百分位。实现上先把 pct 映射成数组下标，再做边界保护。
 * compute_stats() 用它生成 p90/p99。 */
static uint64_t percentile_u64(const uint64_t *sorted, int n, int pct)
{
    size_t idx;

    if (!sorted || n <= 0)
        return 0;
    if (pct <= 0)
        return sorted[0];
    if (pct >= 100)
        return sorted[n - 1];
    idx = (size_t)(((long long)(n - 1) * pct + 99) / 100);
    if (idx >= (size_t)n)
        idx = (size_t)n - 1;
    return sorted[idx];
}

static int compute_stats(const uint64_t *samples, int count, uint64_t slow_threshold,
                         struct stats *out)
{
    uint64_t *sorted;
    uint64_t sum = 0;

    if (!samples || !out || count <= 0)
        return -1;

    sorted = malloc((size_t)count * sizeof(*sorted));
    if (!sorted)
        return -1;
    memcpy(sorted, samples, (size_t)count * sizeof(*sorted));
    qsort(sorted, (size_t)count, sizeof(*sorted), cmp_u64);

    out->min = sorted[0];
    out->max = sorted[count - 1];
    out->median = sorted[count / 2];
    out->p90 = percentile_u64(sorted, count, 90);
    out->p99 = percentile_u64(sorted, count, 99);
    out->slow_count = 0;

    for (int i = 0; i < count; i++) {
        sum += samples[i];
        if (samples[i] > slow_threshold)
            out->slow_count++;
    }
    out->mean = (double)sum / (double)count;

    free(sorted);
    return 0;
}

/* victim_thread_main 是“另一颗核上的 victim 执行体”。这里用 thread 而不是 process，原因是：
 * 1) thread 更容易共享同一块映射和同步原语；2) sched_setaffinity 可以把不同 thread 绑定到不同 CPU，
 * 因此完全可以实现“attacker 在核 A、victim 在线程 B 所在核 C”；3) 对共享 L2 来说关键是不同 core 上
 * 是否访问同一物理 cache set，而不是一定要用不同进程。若后续要研究跨地址空间影响，再换 process 版本即可。 */
static void *victim_thread_main(void *arg)
{
    struct victim_ctx *ctx = arg;

    if (!ctx)
        return NULL;
    if (bind_to_cpu(ctx->victim_cpu) != 0)
        fprintf(stderr, "warning: bind victim thread to cpu %d failed: %s\n",
                ctx->victim_cpu, strerror(errno));

    for (;;) {
        // go_barrier 让 attacker/victim 每轮同步起跑：attacker 放行后 victim 才开始本轮插入；等 victim 做完后，done_barrier 再把控制权交回 attacker。
        pthread_barrier_wait(&ctx->go_barrier);
        if (ctx->stop)
            break;

        if (ctx->do_victim) {
            for (int i = 0; i < ctx->victim_line_count; i++)
                g_sink += ctx->victim_lines[i][0];
        }

        pthread_barrier_wait(&ctx->done_barrier);
    }

    return NULL;
}

/* run_phase 是每一大组样本(control 或 victim)的核心循环：
 *   1) 先 touch B 再 touch A，固定 A 在替换队列中的相对次序；
 *   2) 调用 apply_prep_mode 做本轮准备；
 *   3) 通过 barrier 放行 victim 线程，可选地插入 B 的前 victim_lines 条；
 *   4) attacker 对 A[probe_slot] 做 timed_load，把结果写入 samples[r]。
 * 其中 do_victim=0 生成 control 样本，do_victim=1 生成 victim 样本。 */
static int run_phase(const struct timer_ctx *timer,
                     enum prep_mode prep_mode,
                     int cache_fd,
                     struct victim_ctx *victim,
                     volatile uint8_t *const *alt_lines,
                     volatile uint8_t *const *attacker_lines,
                     int probe_slot,
                     uint64_t timer_overhead,
                     int rounds,
                     int do_victim,
                     uint64_t *samples)
{
    if (!timer || !victim || !alt_lines || !attacker_lines || !samples)
        return -1;
    if (probe_slot < 0 || probe_slot >= (int)L2_NUM_WAYS)
        return -1;

    for (int r = 0; r < rounds; r++) {
        // 因为先前已经用 B 的 16 条 line 填满了同一组，而 A 和 B 又是同 set 的另一组 16 条 line；随后第一次把 A 重新装入时，A 的每一条都必须替换掉 B 中一条，因此对 A 来说这一步必然是 miss。
        /*
         * Build a known FIFO state:
         *   1) Fill alternate set B.
         *   2) Fill attack set A.
         * Because A and B are disjoint 16-line congruent sets inside one 2 MiB page,
         * all A insertions in step (2) are guaranteed misses, so A[0] becomes the
         * oldest line and A[15] the newest.
         */
        touch_line_set(alt_lines, (int)L2_NUM_WAYS);
        touch_line_set(attacker_lines, (int)L2_NUM_WAYS);

        if (apply_prep_mode(prep_mode, cache_fd, attacker_lines[probe_slot],
                            (void *)(uintptr_t)timed_load) != 0) {
            fprintf(stderr, "prep mode %s failed: %s\n",
                    prep_mode_name(prep_mode), strerror(errno));
            return -1;
        }

        // 这里已经有长期驻留的 victim 线程了；每轮只需通过 do_victim + barrier 控制它“这轮执行/不执行”，没必要反复创建新线程。
        victim->do_victim = do_victim;
        pthread_barrier_wait(&victim->go_barrier);
        pthread_barrier_wait(&victim->done_barrier);

        samples[r] = timed_load(timer, attacker_lines[probe_slot], timer_overhead);
    }

    return 0;
}

int main(int argc, char **argv)
{
    /* set_index 指 L2 的 set 编号(0..1023)；victim_lines 指 victim 每轮从替代集合 B 插入多少条同组线。
     * 之所以要显式选 set，是因为不同 set 的背景噪声可能不同；显式选 victim_lines 是因为它控制“挤出强度”。
     * probe_slot 是 attacker 想测哪一条 A 组线；它与 set_index 无直接数学关系，只是“同一个 set 内的第几条线”。
     * have_prep_mode/ have_timer_backend 表示命令行是否显式指定了该选项；若没有，则走默认/auto 路径。 */
    struct exp_cfg cfg = {
        .rounds = DEFAULT_ROUNDS,
        .set_index = DEFAULT_SET_INDEX,
        .victim_lines = DEFAULT_VICTIM_LINES,
        .attacker_cpu = DEFAULT_ATTACKER_CPU,
        .victim_cpu = DEFAULT_VICTIM_CPU,
        .probe_slot = DEFAULT_PROBE_SLOT,
        .warmup_rounds = DEFAULT_WARMUP_ROUNDS,
        .have_prep_mode = 1,
        .prep_mode = PREP_CACHEOPS_CIALL,
    };
    /* timer 保存当前计时后端；mapping 保存实验窗口（含 THP/HugeTLB 验证信息）；victim 负责跨核 victim 线程
     * 的同步与参数；attacker_lines/alt_lines/victim_lines 分别是 A 组、B 组、以及 victim 实际要访问的行指针；
     * control_samples/victim_samples 保存两类样本；threshold/control_stats/victim_stats 保存统计结果。 */
    struct timer_ctx timer;
    struct mapping map;
    struct victim_ctx victim = { 0 };
    pthread_t victim_thread;
    volatile uint8_t *attacker_lines[L2_NUM_WAYS];
    volatile uint8_t *alt_lines[L2_NUM_WAYS];
    volatile uint8_t *victim_lines[L2_NUM_WAYS];
    uint64_t *control_samples = NULL;
    uint64_t *victim_samples = NULL;
    struct stats control_stats = { 0 };
    struct stats victim_stats = { 0 };
    uint64_t timer_overhead = 0;
    uint64_t threshold = 0;
    int cache_fd = -1;
    int thread_created = 0;
    int barrier_init = 0;
    int timer_init_ok = 0;
    int rc = 1;

    memset(&timer, 0, sizeof(timer));
    // perf_fd=-1 表示 timer_ctx 里当前还没有打开任何 perf fd；后续若选择 perf/rdcycle/rdinstret 路径，会改成有效 fd。
    timer.perf_fd = -1;
    memset(&map, 0, sizeof(map));

    /* 参数顺序：rounds, set_index, victim_lines, attacker_cpu, victim_cpu, probe_slot,
     * timer_backend, prep_mode。可用 --help 查看完整说明。 */
    if (argc > 1 && strcmp(argv[1], "--help") == 0) {
        usage(argv[0]);
        return 0;
    }
    if (argc > 1 && parse_int_arg(argv[1], &cfg.rounds) != 0)
        goto bad_args;
    if (argc > 2 && parse_int_arg(argv[2], &cfg.set_index) != 0)
        goto bad_args;
    if (argc > 3 && parse_int_arg(argv[3], &cfg.victim_lines) != 0)
        goto bad_args;
    if (argc > 4 && parse_int_arg(argv[4], &cfg.attacker_cpu) != 0)
        goto bad_args;
    if (argc > 5 && parse_int_arg(argv[5], &cfg.victim_cpu) != 0)
        goto bad_args;
    if (argc > 6 && parse_int_arg(argv[6], &cfg.probe_slot) != 0)
        goto bad_args;
    if (argc > 7 && parse_timer_backend_arg(argv[7], &cfg.have_timer_backend,
                                            &cfg.timer_backend) != 0)
        goto bad_args;
    if (argc > 8 && parse_prep_mode_arg(argv[8], &cfg.have_prep_mode, &cfg.prep_mode) != 0)
        goto bad_args;

    if (cfg.rounds <= 0 || cfg.set_index < 0 || cfg.set_index >= (int)L2_NUM_SETS ||
        cfg.victim_lines <= 0 || cfg.victim_lines > (int)L2_NUM_WAYS ||
        cfg.probe_slot < 0 || cfg.probe_slot >= (int)L2_NUM_WAYS ||
        cfg.attacker_cpu < 0 || cfg.victim_cpu < 0 || cfg.attacker_cpu == cfg.victim_cpu) {
        goto bad_args;
    }

    if (bind_to_cpu(cfg.attacker_cpu) != 0) {
        fprintf(stderr, "bind attacker thread to cpu %d failed: %s\n",
                cfg.attacker_cpu, strerror(errno));
        goto out;
    }

    if (cfg.have_timer_backend) {
        if (timer_init_preferred(&timer, cfg.timer_backend) != 0) {
            fprintf(stderr, "timer init failed for backend %s\n",
                    timer_backend_name(cfg.timer_backend));
            goto out;
        }
    } else {
        if (timer_init(&timer) != 0) {
            fprintf(stderr, "timer init failed\n");
            goto out;
        }
    }
    timer_init_ok = 1;
    timer_overhead = calibrate_timer_overhead(&timer);

    if (prep_mode_needs_cacheops(cfg.prep_mode)) {
        cache_fd = open_cache_ops();
        if (cache_fd < 0) {
            fprintf(stderr,
                    "open /dev/cache_ops failed: %s\n"
                    "Selected prep_mode=%s requires cache_ops; choose fence/fence_i or a direct\n"
                    "user-space cache instruction mode to avoid /dev/cache_ops.\n",
                    strerror(errno), prep_mode_name(cfg.prep_mode));
            goto out;
        }
    }

    if (alloc_mapping(&map) != 0)
        goto out;

    for (int i = 0; i < (int)L2_NUM_WAYS; i++) {
        attacker_lines[i] = map.window + (size_t)cfg.set_index * CACHE_LINE_SIZE +
                            (size_t)i * L2_SET_STRIDE;
        alt_lines[i] = map.window + (size_t)cfg.set_index * CACHE_LINE_SIZE +
                       (size_t)(ALT_SET_OFFSET + i) * L2_SET_STRIDE;
        victim_lines[i] = alt_lines[i];
    }

    control_samples = calloc((size_t)cfg.rounds, sizeof(*control_samples));
    victim_samples = calloc((size_t)cfg.rounds, sizeof(*victim_samples));
    if (!control_samples || !victim_samples) {
        fprintf(stderr, "sample allocation failed\n");
        goto out;
    }

    victim.victim_lines = victim_lines;
    victim.victim_line_count = cfg.victim_lines;
    victim.victim_cpu = cfg.victim_cpu;
    if (pthread_barrier_init(&victim.go_barrier, NULL, 2) != 0 ||
        pthread_barrier_init(&victim.done_barrier, NULL, 2) != 0) {
        fprintf(stderr, "pthread_barrier_init failed\n");
        goto out;
    }
    barrier_init = 1;

    if (pthread_create(&victim_thread, NULL, victim_thread_main, &victim) != 0) {
        fprintf(stderr, "pthread_create failed\n");
        goto out;
    }
    thread_created = 1;

    {
        int prep_sig = 0;
        if (prep_mode_selftest(cfg.prep_mode, attacker_lines[cfg.probe_slot],
                               (void *)(uintptr_t)timed_load, &prep_sig) != 0) {
            fprintf(stderr, "prep mode %s self-test failed", prep_mode_name(cfg.prep_mode));
            if (prep_sig == SIGILL)
                fprintf(stderr, " (SIGILL)");
            else if (prep_sig == SIGSEGV)
                fprintf(stderr, " (SIGSEGV)");
            fprintf(stderr, "\n");
            goto out;
        }
    }

    printf("allocator       : %s\n", ALLOC_MODE_NAME);
    printf("timer backend   : %s\n", timer.name);
    printf("prep mode       : %s\n", prep_mode_name(cfg.prep_mode));
    printf("timer overhead  : %" PRIu64 " ticks\n", timer_overhead);
    printf("cache geometry  : L2 1 MiB / %u-way / %u sets / %u B line / congruent stride=%u B\n",
           L2_NUM_WAYS, L2_NUM_SETS, CACHE_LINE_SIZE, L2_SET_STRIDE);
    printf("cpus            : attacker=%d victim=%d\n", cfg.attacker_cpu, cfg.victim_cpu);
    printf("set/probe       : set=%d probe_slot=%d victim_lines=%d rounds=%d warmup=%d\n",
           cfg.set_index, cfg.probe_slot, cfg.victim_lines, cfg.rounds, cfg.warmup_rounds);
    printf("mapping         : Size=%zu kB KernelPageSize=%zu kB MMUPageSize=%zu kB "
           "AnonHugePages=%zu kB VmFlags=%s\n",
           map.info.size_kb, map.info.kernel_page_kb, map.info.mmu_page_kb,
           map.info.anon_huge_kb, map.info.vmflags[0] ? map.info.vmflags : "(none)");

    if (cfg.warmup_rounds > 0) {
        uint64_t *warm = calloc((size_t)cfg.warmup_rounds, sizeof(*warm));
        if (!warm) {
            fprintf(stderr, "warmup allocation failed\n");
            goto out;
        }
        if (run_phase(&timer, cfg.prep_mode, cache_fd, &victim, alt_lines, attacker_lines,
                      cfg.probe_slot, timer_overhead, cfg.warmup_rounds, 0, warm) != 0 ||
            run_phase(&timer, cfg.prep_mode, cache_fd, &victim, alt_lines, attacker_lines,
                      cfg.probe_slot, timer_overhead, cfg.warmup_rounds, 1, warm) != 0) {
            free(warm);
            goto out;
        }
        free(warm);
    }

    if (run_phase(&timer, cfg.prep_mode, cache_fd, &victim, alt_lines, attacker_lines,
                  cfg.probe_slot, timer_overhead, cfg.rounds, 0, control_samples) != 0 ||
        run_phase(&timer, cfg.prep_mode, cache_fd, &victim, alt_lines, attacker_lines,
                  cfg.probe_slot, timer_overhead, cfg.rounds, 1, victim_samples) != 0)
        goto out;

    if (compute_stats(control_samples, cfg.rounds, 0, &control_stats) != 0 ||
        compute_stats(victim_samples, cfg.rounds, 0, &victim_stats) != 0) {
        fprintf(stderr, "compute_stats failed\n");
        goto out;
    }

    threshold = (control_stats.median + victim_stats.median) / 2;
    if (compute_stats(control_samples, cfg.rounds, threshold, &control_stats) != 0 ||
        compute_stats(victim_samples, cfg.rounds, threshold, &victim_stats) != 0) {
        fprintf(stderr, "compute_stats failed\n");
        goto out;
    }

    printf("\n== control (no victim insertion) ==\n");
    printf("min=%" PRIu64 " median=%" PRIu64 " mean=%.2f p90=%" PRIu64
           " p99=%" PRIu64 " max=%" PRIu64 "\n",
           control_stats.min, control_stats.median, control_stats.mean,
           control_stats.p90, control_stats.p99, control_stats.max);

    printf("\n== victim (same-set insertion on sibling core) ==\n");
    printf("min=%" PRIu64 " median=%" PRIu64 " mean=%.2f p90=%" PRIu64
           " p99=%" PRIu64 " max=%" PRIu64 "\n",
           victim_stats.min, victim_stats.median, victim_stats.mean,
           victim_stats.p90, victim_stats.p99, victim_stats.max);

    printf("\n== classification ==\n");
    printf("slow-threshold=%" PRIu64 " ticks (midpoint of control/victim medians)\n", threshold);
    printf("control slow ratio = %d/%d (%.2f%%)\n",
           control_stats.slow_count, cfg.rounds,
           100.0 * (double)control_stats.slow_count / (double)cfg.rounds);
    printf("victim  slow ratio = %d/%d (%.2f%%)\n",
           victim_stats.slow_count, cfg.rounds,
           100.0 * (double)victim_stats.slow_count / (double)cfg.rounds);
    printf("delta median = %" PRId64 " ticks\n",
           (int64_t)victim_stats.median - (int64_t)control_stats.median);
    printf("delta mean   = %.2f ticks\n", victim_stats.mean - control_stats.mean);

    if (victim_stats.median > control_stats.median &&
        victim_stats.slow_count > control_stats.slow_count) {
        printf("result        : visible L2 Prime+Probe signal on probe_slot=%d\n", cfg.probe_slot);
    } else {
        printf("result        : signal not clearly separated; rerun with another set/probe slot\n");
    }

    rc = 0;

    // out 是统一清理出口：中途任一步失败都 goto out，集中释放线程、barrier、样本数组、映射和 timer 资源。
out:
    if (thread_created) {
        victim.stop = 1;
        pthread_barrier_wait(&victim.go_barrier);
        pthread_join(victim_thread, NULL);
    }
    if (barrier_init) {
        pthread_barrier_destroy(&victim.go_barrier);
        pthread_barrier_destroy(&victim.done_barrier);
    }
    free(control_samples);
    free(victim_samples);
    free_mapping(&map);
    if (cache_fd >= 0)
        close(cache_fd);
    if (timer_init_ok)
        timer_close(&timer);
    return rc;

bad_args:
    usage(argv[0]);
    return 1;
}
