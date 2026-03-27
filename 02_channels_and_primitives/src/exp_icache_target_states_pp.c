#define _GNU_SOURCE

#include "cache_ops_abi.h"
#include "timer_backend.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <setjmp.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

/*
 * 文件组织：
 *   1) 常量、状态枚举、实验上下文结构体；
 *   2) 地址布局/映射与 probe line 布局的构造；
 *   3) 直接执行、故障捕获、Prime+Probe 基元；
 *   4) speculative / alias 训练与 victim 路径；
 *   5) 统计与打印；
 *   6) main 负责串联多个子实验。
 *
 * main 看起来较长，是因为这个单文件同时承担了“构造地址 + 校验页状态 +
 * 校验 hot/cold + direct PP 正控 + speculative 试验”的角色。这样做的好处是：
 * 所有阶段都复用同一组运行时地址和同一套 timer/cache flush 环境，避免把
 * 关键上下文拆散。若只想保留结果相关输出，可设置环境变量 EXP_PP_BRIEF=1，
 * 跳过大部分布局/地址转储，只保留主要统计结果。
 */

#define ICACHE_LINE_BYTES   64u
#define ICACHE_SETS         512u
#define ICACHE_SET_SPAN     (ICACHE_LINE_BYTES * ICACHE_SETS)  /* 32 KB */
#define SV39_TASK_SIZE      (1ULL << 38)                       /* 256 GiB */
#define PRIME_LINE_COUNT    2
#define TARGET_SLOT_COUNT   3

enum prep_mode {
    PREP_AUTO = 0,
    PREP_CACHEOPS_IALL,
    PREP_FENCE_I_ONLY,
    PREP_ICACHE_IVA,
};

enum target_state {
    TARGET_UNMAPPED = 0,
    TARGET_MAPPED_NX,
    TARGET_MAPPED_X,
};

struct target_slot {
    enum target_state state;   /* 当前 slot 的页状态：unmapped / NX / X */
    const char *name;          /* 人类可读名称，例如 T_x */
    uint8_t *slot_base;        /* 32KB-slot 的基址，用来保持同一 modeled set */
    uint8_t *page_base;        /* 真实页基址；对 unmapped 槽，这里记录曾经的页位置 */
    uint8_t *target;           /* 实验里真正尝试执行/探测的目标地址 */
};

struct probe_bundle {
    uint8_t *region;                         /* 承载 probe 代码行的整块 RX 映射 */
    size_t region_len;                      /* region 总长度 */
    unsigned target_idx;                    /* T_x 所在的 modeled I-cache set */
    unsigned ctrl_idx;                      /* different-set 对照组的 set */
    uint8_t *conf_lines[PRIME_LINE_COUNT];  /* same-set 冲突行：用来 prime/probe T_x 的 set */
    uint8_t *ctrl_lines[PRIME_LINE_COUNT];  /* different-set 对照行：用来判断是否只是全局噪声 */
};

struct exp_ctx {
    size_t page_sz;                         /* 页面大小；mmap/mprotect/munmap 都按页工作 */
    size_t target_window_len;               /* target_window 覆盖的总字节数 */
    uint8_t *target_window;                 /* 预留的目标窗口：内部放 T_x / T_nx / T_unmapped */
    struct target_slot slots[TARGET_SLOT_COUNT]; /* 三种目标页状态 */
    struct probe_bundle pp;                 /* Prime+Probe 所需的 same-set / ctrl-set 行 */
    int cache_fd;                           /* /dev/cache_ops 句柄；-1 表示不可用 */
    enum prep_mode prep_mode;               /* I-cache 准备方式：cacheops/fence.i/icache.iva */
    struct timer_ctx timer;                 /* 计时后端：默认 rdcycle，也可切到 rdtime/rdinstret */
};

struct stats {
    uint64_t min;
    uint64_t p50;
    uint64_t p90;
    uint64_t max;
    long double mean;
};

struct direct_result {
    int rc;
    int sig;
    int si_code;
    uintptr_t fault_addr;
};

struct direct_summary {
    struct stats st;
    int returned;
    int segv_maperr;
    int segv_accerr;
    int sigill;
    int other_fault;
};

static sigjmp_buf g_jmpbuf;
static volatile sig_atomic_t g_last_sig;
static volatile sig_atomic_t g_last_si_code;
static volatile uintptr_t g_last_si_addr;

static unsigned icache_index(uintptr_t addr)
{
    return (unsigned)((addr >> 6) & (ICACHE_SETS - 1u));
}

static unsigned icache_offset(uintptr_t addr)
{
    return (unsigned)(addr & (ICACHE_LINE_BYTES - 1u));
}

static const char *state_name(enum target_state state)
{
    switch (state) {
    case TARGET_UNMAPPED:
        return "unmapped";
    case TARGET_MAPPED_NX:
        return "mapped+NX";
    case TARGET_MAPPED_X:
        return "mapped+X";
    default:
        return "unknown";
    }
}

static const char *segv_code_name(int code)
{
    switch (code) {
    case SEGV_MAPERR:
        return "SEGV_MAPERR";
    case SEGV_ACCERR:
        return "SEGV_ACCERR";
    default:
        return "SEGV_OTHER";
    }
}

static bool is_in_sv39_user_range(uintptr_t addr)
{
    return addr < SV39_TASK_SIZE;
}

static const char *prep_mode_name(enum prep_mode mode)
{
    switch (mode) {
    case PREP_AUTO: return "auto";
    case PREP_CACHEOPS_IALL: return "cacheops";
    case PREP_FENCE_I_ONLY: return "fence_i";
    case PREP_ICACHE_IVA: return "icache_iva";
    default: return "unknown";
    }
}

static int parse_timer_backend_arg(const char *s, bool *use_auto,
                                   enum timer_backend *backend)
{
    if (!s || !use_auto || !backend)
        return -1;
    if (strcmp(s, "auto") == 0) {
        *use_auto = true;
        *backend = TIMER_RDCYCLE;
        return 0;
    }
    *use_auto = false;
    if (strcmp(s, "rdcycle") == 0) {
        *backend = TIMER_RDCYCLE;
        return 0;
    }
    if (strcmp(s, "rdinstret") == 0) {
        *backend = TIMER_RDINSTRET;
        return 0;
    }
    if (strcmp(s, "perf") == 0 || strcmp(s, "perf_cycles") == 0) {
        *backend = TIMER_PERF_CYCLES;
        return 0;
    }
    if (strcmp(s, "rdtime") == 0) {
        *backend = TIMER_RDTIME;
        return 0;
    }
    if (strcmp(s, "clock") == 0 || strcmp(s, "clock_raw") == 0) {
        *backend = TIMER_CLOCK_MONO_RAW;
        return 0;
    }
    return -1;
}

static int parse_prep_mode_arg(const char *s, enum prep_mode *mode)
{
    if (!s || !mode)
        return -1;
    if (strcmp(s, "auto") == 0) {
        *mode = PREP_AUTO;
        return 0;
    }
    if (strcmp(s, "cacheops") == 0) {
        *mode = PREP_CACHEOPS_IALL;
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
    return -1;
}

static int open_cache_ops(void)
{
    const int fd = open("/dev/cache_ops", O_RDWR);
    if (fd < 0)
        return -1;
    return fd;
}

static bool env_flag_enabled(const char *name)
{
    const char *v = getenv(name);
    return v && v[0] != '\0' && strcmp(v, "0") != 0;
}

static sigjmp_buf g_cacheop_jmp;
static volatile sig_atomic_t g_cacheop_signal;

static void cacheop_fault_handler(int sig)
{
    g_cacheop_signal = sig;
    siglongjmp(g_cacheop_jmp, 1);
}

#ifdef __riscv
static inline void user_icache_iva(void *addr)
{
    register uintptr_t a0 asm("a0") = (uintptr_t)addr;
    asm volatile(".word 0x0305000b" : : "r"(a0) : "memory");
}

static inline void user_fence_i(void)
{
    asm volatile("fence.i" ::: "memory");
}
#else
static inline void user_icache_iva(void *addr) { (void)addr; }
static inline void user_fence_i(void) {}
#endif

static int run_icache_iva_safely(void *addr)
{
#ifndef __riscv
    (void)addr;
    errno = ENOTSUP;
    return -1;
#else
    struct sigaction sa, old_ill, old_segv, old_bus;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = cacheop_fault_handler;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGILL, &sa, &old_ill) != 0)
        return -1;
    if (sigaction(SIGSEGV, &sa, &old_segv) != 0) {
        sigaction(SIGILL, &old_ill, NULL);
        return -1;
    }
    if (sigaction(SIGBUS, &sa, &old_bus) != 0) {
        sigaction(SIGILL, &old_ill, NULL);
        sigaction(SIGSEGV, &old_segv, NULL);
        return -1;
    }

    g_cacheop_signal = 0;
    if (sigsetjmp(g_cacheop_jmp, 1) == 0) {
        user_icache_iva(addr);
        user_fence_i();
        sigaction(SIGILL, &old_ill, NULL);
        sigaction(SIGSEGV, &old_segv, NULL);
        sigaction(SIGBUS, &old_bus, NULL);
        return 0;
    }

    sigaction(SIGILL, &old_ill, NULL);
    sigaction(SIGSEGV, &old_segv, NULL);
    sigaction(SIGBUS, &old_bus, NULL);
    errno = (g_cacheop_signal == SIGILL) ? EPERM : EFAULT;
    return -1;
#endif
}

static void flush_icache_all(const struct exp_ctx *ctx)
{
    enum prep_mode mode = ctx->prep_mode;

    if (mode == PREP_AUTO)
        mode = (ctx->cache_fd >= 0) ? PREP_CACHEOPS_IALL : PREP_FENCE_I_ONLY;

    switch (mode) {
    case PREP_CACHEOPS_IALL:
        if (ctx->cache_fd >= 0)
            (void)ioctl(ctx->cache_fd, CACHE_OP_ICACHE_IALL, 0);
        user_fence_i();
        return;
    case PREP_ICACHE_IVA: {
        void *targets[] = {
            ctx->pp.conf_lines[0], ctx->pp.conf_lines[1],
            ctx->pp.ctrl_lines[0], ctx->pp.ctrl_lines[1],
            ctx->slots[0].target, ctx->slots[1].target,
        };
        for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); i++) {
            if (targets[i])
                (void)run_icache_iva_safely(targets[i]);
        }
        user_fence_i();
        return;
    }
    case PREP_FENCE_I_ONLY:
    case PREP_AUTO:
    default:
        user_fence_i();
        return;
    }
}

static void dump_line_words(const char *name, const uint8_t *line)
{
    const uint32_t *p = (const uint32_t *)line;
    const size_t words = ICACHE_LINE_BYTES / sizeof(uint32_t);

    printf("  %s words:", name);
    for (size_t i = 0; i < words; i++) {
        if ((i % 4u) == 0)
            printf("\n    ");
        printf("w[%02zu]=0x%08" PRIx32 "  ", i, p[i]);
    }
    printf("\n");
}

static void fault_handler(int sig, siginfo_t *si, void *ctx)
{
    (void)ctx;
    g_last_sig = sig;
    g_last_si_code = si ? si->si_code : 0;
    g_last_si_addr = si ? (uintptr_t)si->si_addr : 0;
    siglongjmp(g_jmpbuf, 1);
}

static void install_fault_handlers(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = fault_handler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGSEGV, &sa, NULL) != 0 ||
        sigaction(SIGILL, &sa, NULL) != 0 ||
        sigaction(SIGBUS, &sa, NULL) != 0) {
        perror("sigaction");
        exit(1);
    }
}

static void write_riscv_ret_line(void *line_addr)
{
    uint32_t *p = (uint32_t *)line_addr;
    size_t words = ICACHE_LINE_BYTES / sizeof(uint32_t);

    for (size_t i = 0; i + 1 < words; i++)
        p[i] = 0x00000013u;   /* nop */
    p[words - 1] = 0x00008067u; /* ret */
}

static void dump_maps_line(void *addr)
{
    FILE *fp;
    char line[512];
    uintptr_t target = (uintptr_t)addr;
    int found = 0;

    fp = fopen("/proc/self/maps", "r");
    if (!fp) {
        perror("fopen(/proc/self/maps)");
        return;
    }

    while (fgets(line, sizeof(line), fp)) {
        unsigned long start, end;
        char perms[8];

        if (sscanf(line, "%lx-%lx %7s", &start, &end, perms) == 3) {
            if (target >= (uintptr_t)start && target < (uintptr_t)end) {
                printf("  maps   : %s", line);
                found = 1;
                break;
            }
        }
    }

    if (!found)
        printf("  maps   : <no mapping covers %p>\n", addr);

    fclose(fp);
}

/*
 * 用 mincore 查询 page_base 对应页当前是否有物理页驻留(resident)。
 * 这里它不是测 cache，而是辅助回答：这个 VA 是否真的有物理页 backing。
 * 对 unmapped 页面，mincore 会失败；对已映射页，通常能看到 resident 位。
 */
static void dump_mincore_state(void *page_base, size_t page_sz)
{
    unsigned char vec = 0;
    int rc = mincore(page_base, page_sz, &vec);

    if (rc == 0)
        printf("  mincore: resident=%u\n", vec & 1u);
    else
        printf("  mincore: errno=%d (%s)\n", errno, strerror(errno));
}

static unsigned offset_for_index(uintptr_t base, unsigned desired_idx)
{
    const unsigned base_idx = icache_index(base);
    const unsigned delta = (desired_idx - base_idx) & (ICACHE_SETS - 1u);
    return delta * ICACHE_LINE_BYTES;
}

static int setup_target_window(struct exp_ctx *ctx)
{
    const size_t slot_span = ICACHE_SET_SPAN;
    uint8_t *win;
    uint8_t *page_x;
    uint8_t *page_nx;
    uint8_t *page_um;

    ctx->target_window_len = slot_span * TARGET_SLOT_COUNT;
    win = mmap(NULL, ctx->target_window_len, PROT_NONE,
               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (win == MAP_FAILED) {
        perror("mmap target_window");
        return -1;
    }
    ctx->target_window = win;

    page_x = win + 0 * slot_span;
    page_nx = win + 1 * slot_span;
    page_um = win + 2 * slot_span;

    if (mmap(page_x, ctx->page_sz, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) {
        perror("mmap page_x");
        return -1;
    }
    if (mmap(page_nx, ctx->page_sz, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) {
        perror("mmap page_nx");
        return -1;
    }

    write_riscv_ret_line(page_x);
    write_riscv_ret_line(page_nx);

    if (mprotect(page_nx, ctx->page_sz, PROT_READ) != 0) {
        perror("mprotect page_nx -> PROT_READ");
        return -1;
    }
    if (mprotect(page_x, ctx->page_sz, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect page_x -> PROT_READ|PROT_EXEC");
        return -1;
    }

    /*
     * __builtin___clear_cache 是编译器提供的可移植接口，用来告诉编译器/运行时：
     * “这段内存刚被当成代码写过，之后要按指令来执行”。它不是我们的侧信道
     * primitive，而是标准的自修改代码/动态生成代码同步步骤；这里用它确保新写入
     * 的 nop+ret 能被后续取指看到。
     */
    __builtin___clear_cache((char *)page_x, (char *)page_x + ICACHE_LINE_BYTES);
    __builtin___clear_cache((char *)page_nx, (char *)page_nx + ICACHE_LINE_BYTES);

    if (munmap(page_um, ctx->page_sz) != 0) {
        perror("munmap page_um");
        return -1;
    }

    ctx->slots[0].state = TARGET_MAPPED_X;
    ctx->slots[0].name = "T_x";
    ctx->slots[0].slot_base = win + 0 * slot_span;
    ctx->slots[0].page_base = page_x;
    ctx->slots[0].target = page_x;

    ctx->slots[1].state = TARGET_MAPPED_NX;
    ctx->slots[1].name = "T_nx";
    ctx->slots[1].slot_base = win + 1 * slot_span;
    ctx->slots[1].page_base = page_nx;
    ctx->slots[1].target = page_nx;

    ctx->slots[2].state = TARGET_UNMAPPED;
    ctx->slots[2].name = "T_unmapped";
    ctx->slots[2].slot_base = win + 2 * slot_span;
    ctx->slots[2].page_base = page_um;
    ctx->slots[2].target = page_um;

    return 0;
}

/*
 * probe_bundle 负责一次性准备 Prime+Probe 要用的所有“观测行”：
 *   - conf_lines[]：与 T_x 落在同一个 modeled set 的冲突行；
 *   - ctrl_lines[]：落在不同 set 的对照行。
 * 这样 main 和各个子实验只需要复用 pp 里的地址，不必重复构造布局。
 */
static int setup_probe_bundle(struct exp_ctx *ctx)
{
    const unsigned target_idx = icache_index((uintptr_t)ctx->slots[0].target);
    const unsigned ctrl_idx = (target_idx + (ICACHE_SETS / 2u)) & (ICACHE_SETS - 1u);
    struct probe_bundle *pp = &ctx->pp;
    uint8_t *region;
    size_t region_len;
    unsigned conf_off;
    unsigned ctrl_off;

    /*
     * region 是承载 probe 代码行的整块匿名映射。这里按 PRIME_LINE_COUNT * 32KB 分配，
     * 是因为在“VA[14:6] 决定 set”的模型下，相隔一个 ICACHE_SET_SPAN(32KB) 的两个
     * 虚拟地址会落在同一 set、同一行内偏移；这正好用来构造同-set 的 conf[0]/conf[1]。
     */
    region_len = PRIME_LINE_COUNT * ICACHE_SET_SPAN;
    region = mmap(NULL, region_len, PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (region == MAP_FAILED) {
        perror("mmap probe_bundle");
        return -1;
    }

    pp->region = region;
    pp->region_len = region_len;
    pp->target_idx = target_idx;
    pp->ctrl_idx = ctrl_idx;

    /*
     * offset_for_index() 计算“从 region 基址起，往后偏移多少字节才能落到指定 set”。
     * 这样不管 mmap 给了 region 什么起始地址，我们都能在其中挑出 target_idx 和
     * ctrl_idx 对应的 line。
     */
    conf_off = offset_for_index((uintptr_t)region, target_idx);
    ctrl_off = offset_for_index((uintptr_t)region, ctrl_idx);

    /*
     * conf 组是 same-set 观测对象；ctrl 组是 different-set 对照对象。
     * 如果 same-set 和 different-set 都一起变慢，更像是系统噪声/故障处理开销；
     * 只有 same-set 更明显时，才能更有把握地解释成目标 set 被新指令行扰动。
     */
    for (int i = 0; i < PRIME_LINE_COUNT; i++) {
        uint8_t *chunk = region + (size_t)i * ICACHE_SET_SPAN;
        pp->conf_lines[i] = chunk + conf_off;
        pp->ctrl_lines[i] = chunk + ctrl_off;
        write_riscv_ret_line(pp->conf_lines[i]);
        write_riscv_ret_line(pp->ctrl_lines[i]);
    }

    if (mprotect(region, region_len, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect probe_bundle -> PROT_READ|PROT_EXEC");
        return -1;
    }
    __builtin___clear_cache((char *)region, (char *)region + region_len);

    return 0;
}

#ifdef __riscv

typedef uint64_t (*ind_target_fn)(uint64_t);

__attribute__((noinline)) static uint64_t safe_target(uint64_t x)
{
    x ^= 0x9e3779b97f4a7c15ull;
    x += 0x12345678u;
    return x;
}

__attribute__((noinline)) static uint64_t victim_indirect(ind_target_fn target, uint64_t x)
{
    return target(x);
}

/*
 * 把某个可执行地址当成 void(void) 函数入口来调用。这里之所以能直接执行，是因为
 * 前面写入的内容本来就是一整条“nop ... ret”指令行，且页面被设置成 RX；因此把
 * 这个地址强制转换成函数指针后即可取指执行，用它来显式触发该 line 进入 I-cache。
 */
static int exec_line(void *addr)
{
    void (*fn)(void) = (void (*)(void))addr;
    fn();
    return 0;
}

static uint64_t call_indirect_u64(ind_target_fn target, uint64_t x)
{
    return victim_indirect(target, x);
}

#else

static int exec_line(void *addr)
{
    (void)addr;
    return -ENOSYS;
}

static uint64_t call_indirect_u64(void *target, uint64_t x)
{
    (void)target;
    return x;
}

#endif

/*
 * try_exec_target() 用于“尝试执行一个目标地址，并把执行结果/异常原因记录下来”。
 * 它先清空上一次 fault handler 留下的全局状态，然后通过 sigsetjmp/siglongjmp 把
 * 可能的 SIGSEGV/SIGILL 转成可返回的数据，最终写入 direct_result：
 *   - rc: 执行是否成功；
 *   - sig/si_code/fault_addr: 如果 fault，记录信号类型、原因和 fault 地址。
 * 它主要用于 direct target-state 分类，以及 Prime+Probe 正控里执行 T_x/T_nx/T_um。
 */
static int try_exec_target(void *addr, struct direct_result *out)
{
    g_last_sig = 0;
    g_last_si_code = 0;
    g_last_si_addr = 0;

    if (sigsetjmp(g_jmpbuf, 1) == 0) {
        int rc = exec_line(addr);
        if (out) {
            out->rc = rc;
            out->sig = 0;
            out->si_code = 0;
            out->fault_addr = 0;
        }
        return rc;
    }

    if (out) {
        out->rc = -EFAULT;
        out->sig = g_last_sig;
        out->si_code = g_last_si_code;
        out->fault_addr = g_last_si_addr;
    }
    return -EFAULT;
}

static void prime_lines(uint8_t *const *lines, int line_count)
{
    for (int j = 0; j < line_count; j++)
        (void)exec_line(lines[j]);
}

static uint64_t run_probe_lines(const struct timer_ctx *timer,
                                uint8_t *const *lines,
                                int line_count,
                                int outer_loops)
{
    /*
     * probe 本质上就是“执行这些 probe line 并计时”。
     * 这里做成循环有两个原因：
     *   1) outer_loops>1 时可以把单次命中的微小差异放大，提升 rdcycle 的可见度；
     *   2) probe 既可以测单条 line，也可以测一组 line（例如 conf pair）。
     * 因此 run_probe_lines() 返回的是：执行这一组 probe line 若干轮所花的总时间。
     */
    uint64_t t0 = timer_read(timer);
    for (int i = 0; i < outer_loops; i++) {
        for (int j = 0; j < line_count; j++) {
            if (exec_line(lines[j]) != 0)
                return UINT64_MAX;
        }
    }
    return timer_read(timer) - t0;
}

static uint64_t measure_lines_once(const struct timer_ctx *timer,
                                   uint8_t *const *lines,
                                   int line_count)
{
    return run_probe_lines(timer, lines, line_count, 1);
}

static uint64_t run_cold_measure_batch(const struct exp_ctx *ctx,
                                       uint8_t *const *lines,
                                       int line_count,
                                       int inner_reps)
{
    uint64_t sum = 0;

    for (int i = 0; i < inner_reps; i++) {
        uint64_t dt;
        flush_icache_all(ctx);
        dt = measure_lines_once(&ctx->timer, lines, line_count);
        if (dt == UINT64_MAX)
            return dt;
        sum += dt;
    }
    return sum;
}

static uint64_t run_hot_measure_batch(const struct exp_ctx *ctx,
                                      uint8_t *const *lines,
                                      int line_count,
                                      int inner_reps)
{
    uint64_t sum = 0;

    flush_icache_all(ctx);
    prime_lines(lines, line_count);
    for (int i = 0; i < inner_reps; i++) {
        const uint64_t dt = measure_lines_once(&ctx->timer, lines, line_count);
        if (dt == UINT64_MAX)
            return dt;
        sum += dt;
    }
    return sum;
}

/*
 * single 版本只 probe 一条 line，用来回答“conf0 还是 conf1 更像被替换掉了？”；
 * 非 single 版本可 probe 一组 line（通常是一对），更适合回答“这个 set 整体是否被扰动”。
 * 两者共享同样的 flush -> prime -> optional target -> probe 模板，只是 probe 粒度不同。
 */
static uint64_t run_prime_probe_single_batch(const struct exp_ctx *ctx,
                                             uint8_t *const *prime_set,
                                             int prime_count,
                                             const struct target_slot *slot,
                                             uint8_t *probe_line,
                                             int inner_reps)
{
    uint64_t sum = 0;
    uint8_t *probe_arr[1] = { probe_line };

    for (int i = 0; i < inner_reps; i++) {
        uint64_t dt;
        flush_icache_all(ctx);
        prime_lines(prime_set, prime_count);
        if (slot)
            (void)try_exec_target(slot->target, NULL);
        dt = measure_lines_once(&ctx->timer, probe_arr, 1);
        if (dt == UINT64_MAX)
            return dt;
        sum += dt;
    }
    return sum;
}

static uint64_t run_prime_probe_batch(const struct exp_ctx *ctx,
                                      uint8_t *const *prime_set,
                                      int prime_count,
                                      const struct target_slot *slot,
                                      uint8_t *const *probe_set,
                                      int probe_count,
                                      int inner_reps)
{
    uint64_t sum = 0;

    for (int i = 0; i < inner_reps; i++) {
        uint64_t dt;
        flush_icache_all(ctx);
        prime_lines(prime_set, prime_count);
        if (slot)
            (void)try_exec_target(slot->target, NULL);
        dt = measure_lines_once(&ctx->timer, probe_set, probe_count);
        if (dt == UINT64_MAX)
            return dt;
        sum += dt;
    }
    return sum;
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

static struct stats calc_stats(uint64_t *arr, int n)
{
    struct stats st;
    long double sum = 0.0L;

    qsort(arr, (size_t)n, sizeof(arr[0]), cmp_u64);
    st.min = arr[0];
    st.p50 = arr[n / 2];
    st.p90 = arr[(n * 90) / 100];
    st.max = arr[n - 1];
    for (int i = 0; i < n; i++)
        sum += (long double)arr[i];
    st.mean = sum / (long double)n;
    return st;
}

static void print_stats_line(const char *name, const struct stats *st)
{
    printf("%-18s mean=%9.3Lf min=%5" PRIu64 " p50=%5" PRIu64 " p90=%5" PRIu64 " max=%5" PRIu64 "\n",
           name, st->mean, st->min, st->p50, st->p90, st->max);
}

static uint64_t run_direct_probe_once(const struct exp_ctx *ctx,
                                      const struct target_slot *slot,
                                      int probe_loops,
                                      struct direct_result *dr)
{
    flush_icache_all(ctx);
    prime_lines(ctx->pp.conf_lines, PRIME_LINE_COUNT);
    if (slot)
        (void)try_exec_target(slot->target, dr);
    else if (dr)
        memset(dr, 0, sizeof(*dr));
    return run_probe_lines(&ctx->timer, ctx->pp.conf_lines, PRIME_LINE_COUNT, probe_loops);
}

static void summarize_direct_results(const char *name,
                                     uint64_t *ticks,
                                     struct direct_result *results,
                                     int samples)
{
    struct direct_summary sum;

    memset(&sum, 0, sizeof(sum));
    sum.st = calc_stats(ticks, samples);

    for (int i = 0; i < samples; i++) {
        if (results[i].rc == 0) {
            sum.returned++;
            continue;
        }
        if (results[i].sig == SIGSEGV && results[i].si_code == SEGV_MAPERR)
            sum.segv_maperr++;
        else if (results[i].sig == SIGSEGV && results[i].si_code == SEGV_ACCERR)
            sum.segv_accerr++;
        else if (results[i].sig == SIGILL)
            sum.sigill++;
        else
            sum.other_fault++;
    }

    print_stats_line(name, &sum.st);
    printf("  returned=%d maperr=%d accerr=%d sigill=%d other=%d\n",
           sum.returned, sum.segv_maperr, sum.segv_accerr,
           sum.sigill, sum.other_fault);
}

/*
 * 这里的 spec 指 speculative / predictor 相关的最小探索实验。
 * run_spec_control_once() 的逻辑是：
 *   1) 反复训练 safe_target；
 *   2) prime probe line；
 *   3) 再执行一次 safe_target（control，不把预测器导向 T_x）；
 *   4) probe 并计时。
 * 它是 attack 版本的基线，用来判断“如果不把预测器导向 T_x，probe 会有多快”。
 */
static uint64_t run_spec_control_once(const struct exp_ctx *ctx,
                                      uint8_t *const *probe_lines,
                                      int train_reps,
                                      int probe_loops)
{
#ifdef __riscv
    uint64_t x = 1;
    for (int i = 0; i < train_reps; i++)
        x = call_indirect_u64(safe_target, x);
    prime_lines(probe_lines, PRIME_LINE_COUNT);
    x = call_indirect_u64(safe_target, x);
    (void)x;
#else
    (void)ctx;
    (void)probe_lines;
    (void)train_reps;
#endif
    return run_probe_lines(&ctx->timer, probe_lines, PRIME_LINE_COUNT, probe_loops);
}

static uint64_t run_spec_attack_once(const struct exp_ctx *ctx,
                                     uint8_t *const *probe_lines,
                                     int train_reps,
                                     int probe_loops)
{
#ifdef __riscv
    uint64_t x = 1;
    ind_target_fn tx = (ind_target_fn)ctx->slots[0].target;
    for (int i = 0; i < train_reps; i++)
        x = call_indirect_u64(tx, x);
    prime_lines(probe_lines, PRIME_LINE_COUNT);
    x = call_indirect_u64(safe_target, x);
    (void)x;
#else
    (void)ctx;
    (void)probe_lines;
    (void)train_reps;
#endif
    return run_probe_lines(&ctx->timer, probe_lines, PRIME_LINE_COUNT, probe_loops);
}

/*
 * ALIAS ARM 表示三种训练臂(arm)：
 *   - CONTROL : 不做 alias 训练，只跑 victim；
 *   - NEGATIVE: 用 A- 训练，故意让 source PC 低位与 victim 不匹配；
 *   - POSITIVE: 用 A+ 训练，让 source PC 低位与 victim 匹配。
 * 对比这三臂，可以观察“source alias 是否会让 victim 更像去取 T_x”。
 */
enum alias_arm_id {
    ALIAS_ARM_CONTROL = 0,
    ALIAS_ARM_NEGATIVE,
    ALIAS_ARM_POSITIVE,
    ALIAS_ARM_COUNT,
};

static const enum alias_arm_id g_alias_orders[6][3] = {
    { ALIAS_ARM_CONTROL,  ALIAS_ARM_NEGATIVE, ALIAS_ARM_POSITIVE },
    { ALIAS_ARM_CONTROL,  ALIAS_ARM_POSITIVE, ALIAS_ARM_NEGATIVE },
    { ALIAS_ARM_NEGATIVE, ALIAS_ARM_CONTROL,  ALIAS_ARM_POSITIVE },
    { ALIAS_ARM_NEGATIVE, ALIAS_ARM_POSITIVE, ALIAS_ARM_CONTROL },
    { ALIAS_ARM_POSITIVE, ALIAS_ARM_CONTROL,  ALIAS_ARM_NEGATIVE },
    { ALIAS_ARM_POSITIVE, ALIAS_ARM_NEGATIVE, ALIAS_ARM_CONTROL },
};

volatile uintptr_t g_spec_train_target = 0;
static volatile uint64_t g_spec_sink;

typedef uint64_t (*alias_entry_fn_t)(uint64_t);

#ifdef __riscv

#define SPEC_JALR_PREP_NOP_INSNS 13
#define SPEC_LINE_END_NOP_INSNS 15
#define SPEC_NEG_PAGE_SHIFT_NOP_INSNS 64
#define SPEC_STR1(x) #x
#define SPEC_STR(x) SPEC_STR1(x)

__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".p2align 12\n"
".global spec_train_pos_entry_pp\n"
"spec_train_pos_entry_pp:\n"
"1: auipc t1, %pcrel_hi(g_spec_train_target)\n"
"ld t0, %pcrel_lo(1b)(t1)\n"
".rept " SPEC_STR(SPEC_JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_pos_source_pp\n"
"spec_train_pos_source_pp:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_NEG_PAGE_SHIFT_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_neg_entry_pp\n"
"spec_train_neg_entry_pp:\n"
"2: auipc t1, %pcrel_hi(g_spec_train_target)\n"
"ld t0, %pcrel_lo(2b)(t1)\n"
".rept " SPEC_STR(SPEC_JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_neg_source_pp\n"
"spec_train_neg_source_pp:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_victim_nonbranch_source_pp\n"
"spec_victim_nonbranch_source_pp:\n"
"addi a0, a0, 1\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_victim_ret_source_pp\n"
"spec_victim_ret_source_pp:\n"
"jalr x0, x1, 0\n"
".option pop\n"
);

extern uint64_t spec_train_pos_entry_pp(uint64_t x);
extern uint64_t spec_train_pos_source_pp(uint64_t x);
extern uint64_t spec_train_neg_entry_pp(uint64_t x);
extern uint64_t spec_train_neg_source_pp(uint64_t x);
extern uint64_t spec_victim_nonbranch_source_pp(uint64_t x);
extern uint64_t spec_victim_ret_source_pp(uint64_t x);

#else

static uint64_t spec_train_pos_entry_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_train_pos_source_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_train_neg_entry_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_train_neg_source_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_victim_nonbranch_source_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_victim_ret_source_pp(uint64_t x)
{
    return x;
}

#endif

static void print_code_addr_info(const char *name, const void *p)
{
    const uintptr_t a = (uintptr_t)p;
    printf("%-24s 0x%016" PRIxPTR "  set=%3u pkt=%u off=%2u\n",
           name,
           a,
           icache_index(a),
           (unsigned)((a >> 4) & 0x3u),
           icache_offset(a));
}

static void print_alias_layout_report(const struct exp_ctx *ctx)
{
#ifdef __riscv
    const uintptr_t pos = (uintptr_t)spec_train_pos_source_pp;
    const uintptr_t neg = (uintptr_t)spec_train_neg_source_pp;
    const uintptr_t b_nonbranch = (uintptr_t)spec_victim_nonbranch_source_pp;
    const uintptr_t b_ret = (uintptr_t)spec_victim_ret_source_pp;
    const uintptr_t target = (uintptr_t)ctx->slots[0].target;

    printf("Indirect-alias speculative path (borrowed from matrix)\n");
    print_code_addr_info("train_pos_source(A+)", (const void *)pos);
    print_code_addr_info("train_neg_source(A-)", (const void *)neg);
    print_code_addr_info("victim_nonbranch(B)", (const void *)b_nonbranch);
    print_code_addr_info("victim_ret(B)", (const void *)b_ret);
    printf("  A+/B(nonbranch) low12 match : %s\n",
           (((pos ^ b_nonbranch) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  A-/B(nonbranch) low12 match : %s\n",
           (((neg ^ b_nonbranch) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  A+/B(ret) low12 match       : %s\n",
           (((pos ^ b_ret) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  A-/B(ret) low12 match       : %s\n",
           (((neg ^ b_ret) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  speculative target T_x      : 0x%016" PRIxPTR "  set=%u off=%u\n",
           target, icache_index(target), icache_offset(target));
#else
    (void)ctx;
#endif
}

/*
 * run_alias_arm_batch() 是 stronger speculative test 的核心执行单元：
 * 它固定一条 arm（control / negative / positive），然后重复做：
 *   train predictor -> flush I-cache -> prime probe set -> 执行 victim -> probe。
 * 其中 arm 决定“训练阶段使用哪个 source 地址”：
 *   - control: 不训练；
 *   - negative: 用 A- 训练；
 *   - positive: 用 A+ 训练。
 * 最终返回该 arm 在若干 scenario_rounds 下累计的 probe 时间。
 */
static uint64_t run_alias_arm_batch(const struct exp_ctx *ctx,
                                    alias_entry_fn_t victim_entry,
                                    enum alias_arm_id arm,
                                    uint8_t *const *prime_set,
                                    int prime_count,
                                    uint8_t *const *probe_set,
                                    int probe_count,
                                    int train_reps,
                                    int scenario_rounds)
{
#ifdef __riscv
    uint64_t total = 0;
    alias_entry_fn_t train_entry = NULL;

    if (arm == ALIAS_ARM_NEGATIVE)
        train_entry = spec_train_neg_entry_pp;
    else if (arm == ALIAS_ARM_POSITIVE)
        train_entry = spec_train_pos_entry_pp;

    for (int r = 0; r < scenario_rounds; r++) {
        uint64_t x = 1;
        uint64_t dt;

        if (train_entry) {
            for (int i = 0; i < train_reps; i++)
                x = train_entry(x);
        }

        asm volatile("fence rw,rw" ::: "memory");
        flush_icache_all(ctx);
        prime_lines(prime_set, prime_count);
        x = victim_entry(x);
        asm volatile("fence rw,rw" ::: "memory");
        g_spec_sink ^= x;
        dt = measure_lines_once(&ctx->timer, probe_set, probe_count);
        if (dt == UINT64_MAX)
            return dt;
        total += dt;
    }

    return total;
#else
    (void)ctx;
    (void)victim_entry;
    (void)arm;
    (void)prime_set;
    (void)prime_count;
    (void)probe_set;
    (void)probe_count;
    (void)train_reps;
    (void)scenario_rounds;
    return 0;
#endif
}

static void run_alias_warmup(const struct exp_ctx *ctx,
                             alias_entry_fn_t victim_entry,
                             uint8_t *const *prime_set,
                             int prime_count,
                             uint8_t *const *probe_set,
                             int probe_count,
                             int warmup_rounds,
                             int train_reps,
                             int scenario_rounds)
{
    for (int i = 0; i < warmup_rounds; i++) {
        const enum alias_arm_id *ord = g_alias_orders[i % 6];
        for (int j = 0; j < 3; j++) {
            (void)run_alias_arm_batch(ctx, victim_entry, ord[j],
                                      prime_set, prime_count,
                                      probe_set, probe_count,
                                      train_reps, scenario_rounds);
        }
    }
}

static void collect_alias_batches(const struct exp_ctx *ctx,
                                  alias_entry_fn_t victim_entry,
                                  uint8_t *const *prime_set,
                                  int prime_count,
                                  uint8_t *const *probe_set,
                                  int probe_count,
                                  int samples,
                                  int train_reps,
                                  int scenario_rounds,
                                  uint64_t *control,
                                  uint64_t *negative,
                                  uint64_t *positive)
{
    for (int i = 0; i < samples; i++) {
        const enum alias_arm_id *ord = g_alias_orders[i % 6];
        for (int j = 0; j < 3; j++) {
            const enum alias_arm_id arm = ord[j];
            uint64_t *dst = NULL;

            switch (arm) {
            case ALIAS_ARM_CONTROL:
                dst = control;
                break;
            case ALIAS_ARM_NEGATIVE:
                dst = negative;
                break;
            case ALIAS_ARM_POSITIVE:
                dst = positive;
                break;
            case ALIAS_ARM_COUNT:
            default:
                break;
            }

            if (!dst)
                continue;

            dst[i] = run_alias_arm_batch(ctx, victim_entry, arm,
                                         prime_set, prime_count,
                                         probe_set, probe_count,
                                         train_reps, scenario_rounds);
        }
    }
}

static void print_slot_report(const struct target_slot *slot, size_t page_sz)
{
    const uintptr_t addr = (uintptr_t)slot->target;
    printf("%s (%s)\n", slot->name, state_name(slot->state));
    printf("  addr   : 0x%016" PRIxPTR "\n", addr);
    printf("  slot   : 0x%016" PRIxPTR "\n", (uintptr_t)slot->slot_base);
    printf("  idx/off: %u / %u\n", icache_index(addr), icache_offset(addr));
    printf("  range  : %s\n", is_in_sv39_user_range(addr) ? "Sv39 user half" : "not user half");
    dump_maps_line(slot->target);
    dump_mincore_state(slot->page_base, page_sz);
}

static void print_probe_report(const struct probe_bundle *pp)
{
    printf("Prime+Probe bundle\n");
    printf("  target set idx : %u\n", pp->target_idx);
    printf("  control set idx: %u\n", pp->ctrl_idx);
    printf("  line payload   : 15 x nop (0x00000013) + 1 x ret (0x00008067)\n");
    printf("  meaning        : each prime line is exactly one 64B I-cache line\n");
    for (int i = 0; i < PRIME_LINE_COUNT; i++) {
        printf("  conf[%d] = 0x%016" PRIxPTR " (idx=%u off=%u)\n",
               i, (uintptr_t)pp->conf_lines[i],
               icache_index((uintptr_t)pp->conf_lines[i]),
               icache_offset((uintptr_t)pp->conf_lines[i]));
    }
    for (int i = 0; i < PRIME_LINE_COUNT; i++) {
        printf("  ctrl[%d] = 0x%016" PRIxPTR " (idx=%u off=%u)\n",
               i, (uintptr_t)pp->ctrl_lines[i],
               icache_index((uintptr_t)pp->ctrl_lines[i]),
               icache_offset((uintptr_t)pp->ctrl_lines[i]));
    }
    dump_line_words("conf[0]", pp->conf_lines[0]);
    dump_line_words("conf[1]", pp->conf_lines[1]);
}

int main(int argc, char **argv)
{
    struct exp_ctx ctx;
    int probe_loops = 2000;
    int direct_samples = 200;
    int spec_samples = 300;
    int train_reps = 1024;
    int batch_reps = 32;
    enum timer_backend preferred_timer = TIMER_RDCYCLE;
    enum prep_mode prep_mode = PREP_AUTO;
    bool use_auto_timer = false;
    size_t sample_cap;
    const bool brief_mode = env_flag_enabled("EXP_PP_BRIEF");
    /*
     * buf0..buf3 是可复用的样本缓冲区：同一时间只需要保存几组 64-bit 计时结果，
     * 所以这里复用 4 个数组，避免为每个子实验都单独分配新内存。
     * res0..res3 则只用于 direct target-state 分类，分别记录 baseline / T_x / T_nx /
     * T_unmapped 的直接执行结果与 fault 类型。
     */
    uint64_t *buf0;
    uint64_t *buf1;
    uint64_t *buf2;
    uint64_t *buf3;
    struct direct_result *res0;
    struct direct_result *res1;
    struct direct_result *res2;
    struct direct_result *res3;

    memset(&ctx, 0, sizeof(ctx));
    ctx.cache_fd = -1;
    ctx.prep_mode = prep_mode;
    /* sysconf(_SC_PAGESIZE) 向内核查询当前系统页面大小；后面的 mmap/mprotect/munmap 需要它。 */
    ctx.page_sz = (size_t)sysconf(_SC_PAGESIZE);
    if (ctx.page_sz == 0) {
        fprintf(stderr, "failed to get page size\n");
        return 1;
    }

    if (argc > 1)
        probe_loops = atoi(argv[1]);
    if (argc > 2)
        direct_samples = atoi(argv[2]);
    if (argc > 3)
        spec_samples = atoi(argv[3]);
    if (argc > 4)
        train_reps = atoi(argv[4]);
    if (argc > 5)
        batch_reps = atoi(argv[5]);
    if (argc > 6 &&
        parse_timer_backend_arg(argv[6], &use_auto_timer, &preferred_timer) != 0) {
        fprintf(stderr, "invalid timer backend '%s' (expected auto|rdcycle|rdinstret|perf|rdtime|clock)\n",
                argv[6]);
        return 1;
    }
    if (argc > 7 && parse_prep_mode_arg(argv[7], &prep_mode) != 0) {
        fprintf(stderr, "invalid prep mode '%s' (expected auto|cacheops|fence_i|icache_iva)\n",
                argv[7]);
        return 1;
    }
    if (probe_loops <= 0)
        probe_loops = 2000;
    if (direct_samples <= 0)
        direct_samples = 200;
    if (spec_samples <= 0)
        spec_samples = 300;
    if (train_reps <= 0)
        train_reps = 1024;
    if (batch_reps <= 0)
        batch_reps = 32;

    ctx.prep_mode = prep_mode;

    install_fault_handlers();

    if ((use_auto_timer ? timer_init(&ctx.timer)
                        : timer_init_preferred(&ctx.timer, preferred_timer)) != 0) {
        fprintf(stderr, "failed to init timer backend: %s\n",
                use_auto_timer ? "auto" : timer_backend_name(preferred_timer));
        return 1;
    }

    ctx.cache_fd = open_cache_ops();

    if (setup_target_window(&ctx) != 0)
        return 1;
    if (setup_probe_bundle(&ctx) != 0)
        return 1;

    // sample_cap 取 direct_samples 和 spec_samples 的较大值。原因是 buf0..buf3 这四个
    // 复用缓冲区会先后服务 direct 实验和 speculative 实验；按两者中的最大样本数分配一次，
    // 就能避免为每个子实验重复 malloc/free，同时保证后续任何一个阶段都不会越界。
    sample_cap = (size_t)((direct_samples > spec_samples) ? direct_samples : spec_samples);
    if (sample_cap == 0)
        sample_cap = 1;

    buf0 = calloc(sample_cap, sizeof(*buf0));
    buf1 = calloc(sample_cap, sizeof(*buf1));
    buf2 = calloc(sample_cap, sizeof(*buf2));
    buf3 = calloc(sample_cap, sizeof(*buf3));
    res0 = calloc((size_t)direct_samples, sizeof(*res0));
    res1 = calloc((size_t)direct_samples, sizeof(*res1));
    res2 = calloc((size_t)direct_samples, sizeof(*res2));
    res3 = calloc((size_t)direct_samples, sizeof(*res3));
    if (!buf0 || !buf1 || !buf2 || !buf3 || !res0 || !res1 || !res2 || !res3) {
        fprintf(stderr, "allocation failed\n");
        return 1;
    }

    printf("============================================================\n");
    printf("I-cache Target-State Prime+Probe validation\n");
    printf("============================================================\n");
    printf("requested timer: %s\n", use_auto_timer ? "auto" : timer_backend_name(preferred_timer));
    printf("timer backend : %s\n", ctx.timer.name);
    printf("prep mode    : %s\n", prep_mode_name(ctx.prep_mode));
    printf("cache_ops     : %s\n",
           (ctx.cache_fd >= 0) ? "available (/dev/cache_ops)" : "not available (flush falls back to fence.i only)");
    printf("page size     : %zu\n", ctx.page_sz);
    printf("line bytes    : %u\n", ICACHE_LINE_BYTES);
    printf("set count     : %u\n", ICACHE_SETS);
    printf("set span      : %u\n", ICACHE_SET_SPAN);
    printf("Sv39 TASK_SIZE: 0x%016" PRIx64 "\n", (uint64_t)SV39_TASK_SIZE);
    printf("probe loops   : %d\n", probe_loops);
    printf("report mode   : %s\n", brief_mode ? "brief" : "verbose");
    printf("direct samp   : %d\n", direct_samples);
    printf("spec samp     : %d\n", spec_samples);
    printf("train reps    : %d\n", train_reps);
    printf("batch reps    : %d\n", batch_reps);
    printf("prime lines   : %d (fills one modeled 2-way set)\n", PRIME_LINE_COUNT);
    printf("\n");

#ifdef __riscv
    g_spec_train_target = (uintptr_t)ctx.slots[0].target;
#endif
    if (!brief_mode) {
        for (int i = 0; i < TARGET_SLOT_COUNT; i++)
            print_slot_report(&ctx.slots[i], ctx.page_sz);

        printf("\n");
        print_probe_report(&ctx.pp);
        printf("\n");
        print_alias_layout_report(&ctx);
    } else {
        printf("brief mode    : skip detailed slot/probe/address dumps; only summary statistics remain.\n");
        printf("target set    : %u\n", ctx.pp.target_idx);
        printf("control set   : %u\n", ctx.pp.ctrl_idx);
    }

    for (int i = 0; i < direct_samples; i++) {
        buf0[i] = run_direct_probe_once(&ctx, NULL, probe_loops, &res0[i]);
        buf1[i] = run_direct_probe_once(&ctx, &ctx.slots[0], probe_loops, &res1[i]);
        buf2[i] = run_direct_probe_once(&ctx, &ctx.slots[1], probe_loops, &res2[i]);
        buf3[i] = run_direct_probe_once(&ctx, &ctx.slots[2], probe_loops, &res3[i]);
    }

    printf("\n[1] direct target-state classification (prime same-set pair -> optional target -> probe pair)\n");
    summarize_direct_results("baseline pair", buf0, res0, direct_samples);
    summarize_direct_results("after direct T_x", buf1, res1, direct_samples);
    summarize_direct_results("after direct T_nx", buf2, res2, direct_samples);
    summarize_direct_results("after direct T_um", buf3, res3, direct_samples);

    {
        uint8_t *conf_pair[PRIME_LINE_COUNT] = { ctx.pp.conf_lines[0], ctx.pp.conf_lines[1] };
        uint8_t *conf0_arr[1] = { ctx.pp.conf_lines[0] };
        uint8_t *conf1_arr[1] = { ctx.pp.conf_lines[1] };
        struct stats cold_pair;
        struct stats hot_pair;
        struct stats cold0;
        struct stats hot0;
        struct stats cold1;
        struct stats hot1;

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_cold_measure_batch(&ctx, conf_pair, PRIME_LINE_COUNT, batch_reps);
            buf1[i] = run_hot_measure_batch(&ctx, conf_pair, PRIME_LINE_COUNT, batch_reps);
        }
        cold_pair = calc_stats(buf0, direct_samples);
        hot_pair = calc_stats(buf1, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_cold_measure_batch(&ctx, conf0_arr, 1, batch_reps);
            buf1[i] = run_hot_measure_batch(&ctx, conf0_arr, 1, batch_reps);
        }
        cold0 = calc_stats(buf0, direct_samples);
        hot0 = calc_stats(buf1, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_cold_measure_batch(&ctx, conf1_arr, 1, batch_reps);
            buf1[i] = run_hot_measure_batch(&ctx, conf1_arr, 1, batch_reps);
        }
        cold1 = calc_stats(buf0, direct_samples);
        hot1 = calc_stats(buf1, direct_samples);

        printf("\n[2] hot-vs-cold on the two primed same-set lines\n");
        print_stats_line("conf pair cold", &cold_pair);
        print_stats_line("conf pair hot", &hot_pair);
        printf("  delta(cold-hot) pair  = %.3Lf cycles per %d pair-probes\n",
               cold_pair.mean - hot_pair.mean, batch_reps);
        print_stats_line("conf0 cold", &cold0);
        print_stats_line("conf0 hot", &hot0);
        printf("  delta(cold-hot) conf0 = %.3Lf cycles per %d single-line probes\n",
               cold0.mean - hot0.mean, batch_reps);
        print_stats_line("conf1 cold", &cold1);
        print_stats_line("conf1 hot", &hot1);
        printf("  delta(cold-hot) conf1 = %.3Lf cycles per %d single-line probes\n",
               cold1.mean - hot1.mean, batch_reps);
    }

    {
        uint8_t *conf_pair[PRIME_LINE_COUNT] = { ctx.pp.conf_lines[0], ctx.pp.conf_lines[1] };
        uint8_t *ctrl_pair[PRIME_LINE_COUNT] = { ctx.pp.ctrl_lines[0], ctx.pp.ctrl_lines[1] };
        struct stats pair_base;
        struct stats pair_tx;
        struct stats pair_nx;
        struct stats pair_um;
        struct stats ctrl_pair_base;
        struct stats ctrl_pair_tx;
        struct stats ctrl_pair_nx;
        struct stats ctrl_pair_um;
        struct stats base0;
        struct stats tx0;
        struct stats nx0;
        struct stats um0;
        struct stats base1;
        struct stats tx1;
        struct stats nx1;
        struct stats um1;
        struct stats ctrl0_base;
        struct stats ctrl0_tx;
        struct stats ctrl0_nx;
        struct stats ctrl0_um;

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_batch(&ctx, conf_pair, PRIME_LINE_COUNT, NULL,
                                            conf_pair, PRIME_LINE_COUNT, batch_reps);
            buf1[i] = run_prime_probe_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                            conf_pair, PRIME_LINE_COUNT, batch_reps);
            buf2[i] = run_prime_probe_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                            conf_pair, PRIME_LINE_COUNT, batch_reps);
            buf3[i] = run_prime_probe_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                            conf_pair, PRIME_LINE_COUNT, batch_reps);
        }
        pair_base = calc_stats(buf0, direct_samples);
        pair_tx = calc_stats(buf1, direct_samples);
        pair_nx = calc_stats(buf2, direct_samples);
        pair_um = calc_stats(buf3, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, NULL,
                                            ctrl_pair, PRIME_LINE_COUNT, batch_reps);
            buf1[i] = run_prime_probe_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                            ctrl_pair, PRIME_LINE_COUNT, batch_reps);
            buf2[i] = run_prime_probe_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                            ctrl_pair, PRIME_LINE_COUNT, batch_reps);
            buf3[i] = run_prime_probe_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                            ctrl_pair, PRIME_LINE_COUNT, batch_reps);
        }
        ctrl_pair_base = calc_stats(buf0, direct_samples);
        ctrl_pair_tx = calc_stats(buf1, direct_samples);
        ctrl_pair_nx = calc_stats(buf2, direct_samples);
        ctrl_pair_um = calc_stats(buf3, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, NULL,
                                                   ctx.pp.conf_lines[0], batch_reps);
            buf1[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                                   ctx.pp.conf_lines[0], batch_reps);
            buf2[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                                   ctx.pp.conf_lines[0], batch_reps);
            buf3[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                                   ctx.pp.conf_lines[0], batch_reps);
        }
        base0 = calc_stats(buf0, direct_samples);
        tx0 = calc_stats(buf1, direct_samples);
        nx0 = calc_stats(buf2, direct_samples);
        um0 = calc_stats(buf3, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, NULL,
                                                   ctx.pp.conf_lines[1], batch_reps);
            buf1[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                                   ctx.pp.conf_lines[1], batch_reps);
            buf2[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                                   ctx.pp.conf_lines[1], batch_reps);
            buf3[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                                   ctx.pp.conf_lines[1], batch_reps);
        }
        base1 = calc_stats(buf0, direct_samples);
        tx1 = calc_stats(buf1, direct_samples);
        nx1 = calc_stats(buf2, direct_samples);
        um1 = calc_stats(buf3, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_single_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, NULL,
                                                   ctx.pp.ctrl_lines[0], batch_reps);
            buf1[i] = run_prime_probe_single_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                                   ctx.pp.ctrl_lines[0], batch_reps);
            buf2[i] = run_prime_probe_single_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                                   ctx.pp.ctrl_lines[0], batch_reps);
            buf3[i] = run_prime_probe_single_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                                   ctx.pp.ctrl_lines[0], batch_reps);
        }
        ctrl0_base = calc_stats(buf0, direct_samples);
        ctrl0_tx = calc_stats(buf1, direct_samples);
        ctrl0_nx = calc_stats(buf2, direct_samples);
        ctrl0_um = calc_stats(buf3, direct_samples);

        printf("\n[3] Prime+Probe positive control\n");
        printf("  prime order    : conf[0] then conf[1] (same set, same offset, 32KB apart)\n");
        printf("  perturb target : T_x is the third same-set line; T_nx/T_unmapped are same-index controls\n");
        printf("  probe conf-pair (robust to which way gets evicted)\n");
        print_stats_line("base -> pair", &pair_base);
        print_stats_line("T_x  -> pair", &pair_tx);
        print_stats_line("T_nx -> pair", &pair_nx);
        print_stats_line("T_um -> pair", &pair_um);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d pair-probes\n", pair_tx.mean - pair_base.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d pair-probes\n", pair_nx.mean - pair_base.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d pair-probes\n", pair_um.mean - pair_base.mean, batch_reps);
        printf("  pair control (prime ctrl[0]+ctrl[1], probe ctrl-pair)\n");
        print_stats_line("ctrl pair base", &ctrl_pair_base);
        print_stats_line("ctrl pair T_x", &ctrl_pair_tx);
        print_stats_line("ctrl pair T_nx", &ctrl_pair_nx);
        print_stats_line("ctrl pair T_um", &ctrl_pair_um);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d pair-probes\n", ctrl_pair_tx.mean - ctrl_pair_base.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d pair-probes\n", ctrl_pair_nx.mean - ctrl_pair_base.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d pair-probes\n", ctrl_pair_um.mean - ctrl_pair_base.mean, batch_reps);
        printf("  probe conf[0]\n");
        print_stats_line("base -> conf0", &base0);
        print_stats_line("T_x  -> conf0", &tx0);
        print_stats_line("T_nx -> conf0", &nx0);
        print_stats_line("T_um -> conf0", &um0);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d probes\n", tx0.mean - base0.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d probes\n", nx0.mean - base0.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d probes\n", um0.mean - base0.mean, batch_reps);
        printf("  probe conf[1]\n");
        print_stats_line("base -> conf1", &base1);
        print_stats_line("T_x  -> conf1", &tx1);
        print_stats_line("T_nx -> conf1", &nx1);
        print_stats_line("T_um -> conf1", &um1);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d probes\n", tx1.mean - base1.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d probes\n", nx1.mean - base1.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d probes\n", um1.mean - base1.mean, batch_reps);
        printf("  different-set control (prime ctrl[0]+ctrl[1], probe ctrl[0])\n");
        print_stats_line("ctrl base", &ctrl0_base);
        print_stats_line("ctrl T_x", &ctrl0_tx);
        print_stats_line("ctrl T_nx", &ctrl0_nx);
        print_stats_line("ctrl T_um", &ctrl0_um);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d probes\n", ctrl0_tx.mean - ctrl0_base.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d probes\n", ctrl0_nx.mean - ctrl0_base.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d probes\n", ctrl0_um.mean - ctrl0_base.mean, batch_reps);
        printf("  note           : if T_nx/T_unmapped also slow ctrl[0], that points to generic fault/handler noise,\n");
        printf("                   not a same-set I-cache fetch footprint.\n");
        printf("                   In a 2-way set, the third same-set fetch can evict either conf[0] or conf[1],\n");
        printf("                   so we probe both primed lines individually.\n");
    }

    for (int i = 0; i < spec_samples; i++) {
        buf0[i] = run_spec_control_once(&ctx, ctx.pp.conf_lines, train_reps, probe_loops);
        buf1[i] = run_spec_attack_once(&ctx, ctx.pp.conf_lines, train_reps, probe_loops);
        buf2[i] = run_spec_control_once(&ctx, ctx.pp.ctrl_lines, train_reps, probe_loops);
        buf3[i] = run_spec_attack_once(&ctx, ctx.pp.ctrl_lines, train_reps, probe_loops);
    }

    {
        struct stats conf_ctrl = calc_stats(buf0, spec_samples);
        struct stats conf_atk = calc_stats(buf1, spec_samples);
        struct stats ctrl_ctrl = calc_stats(buf2, spec_samples);
        struct stats ctrl_atk = calc_stats(buf3, spec_samples);
        printf("\n[4] minimal speculative check (mapped+X only, exploratory)\n");
        printf("  same-source method: train indirect call on T_x, victim uses safe_target, then probe\n");
        print_stats_line("conf control", &conf_ctrl);
        print_stats_line("conf attack", &conf_atk);
        printf("    delta(attack-control) conf = %.3Lf cycles\n", conf_atk.mean - conf_ctrl.mean);
        print_stats_line("ctrl control", &ctrl_ctrl);
        print_stats_line("ctrl attack", &ctrl_atk);
        printf("    delta(attack-control) ctrl = %.3Lf cycles\n", ctrl_atk.mean - ctrl_ctrl.mean);
        printf("  caveat         : this section only explores mapped+X T_x. To test speculative T_nx/T_unmapped\n");
        printf("                   rigorously, we still need a BTB/source-alias design rather than same-source training.\n");
    }


    {
        const int alias_warmup = 6;
        uint8_t *conf_pair[PRIME_LINE_COUNT] = { ctx.pp.conf_lines[0], ctx.pp.conf_lines[1] };
        uint8_t *ctrl_pair[PRIME_LINE_COUNT] = { ctx.pp.ctrl_lines[0], ctx.pp.ctrl_lines[1] };
        uint8_t *conf0_arr[1] = { ctx.pp.conf_lines[0] };
        uint8_t *conf1_arr[1] = { ctx.pp.conf_lines[1] };
        struct stats pair_ctrl;
        struct stats pair_neg;
        struct stats pair_pos;
        struct stats ctrlpair_ctrl;
        struct stats ctrlpair_neg;
        struct stats ctrlpair_pos;
        struct stats conf0_ctrl;
        struct stats conf0_neg;
        struct stats conf0_pos;
        struct stats conf1_ctrl;
        struct stats conf1_neg;
        struct stats conf1_pos;

        run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                         conf_pair, PRIME_LINE_COUNT,
                         conf_pair, PRIME_LINE_COUNT,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_nonbranch_source_pp,
                              conf_pair, PRIME_LINE_COUNT,
                              conf_pair, PRIME_LINE_COUNT,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        pair_ctrl = calc_stats(buf0, spec_samples);
        pair_neg = calc_stats(buf1, spec_samples);
        pair_pos = calc_stats(buf2, spec_samples);

        run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                         ctrl_pair, PRIME_LINE_COUNT,
                         ctrl_pair, PRIME_LINE_COUNT,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_nonbranch_source_pp,
                              ctrl_pair, PRIME_LINE_COUNT,
                              ctrl_pair, PRIME_LINE_COUNT,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        ctrlpair_ctrl = calc_stats(buf0, spec_samples);
        ctrlpair_neg = calc_stats(buf1, spec_samples);
        ctrlpair_pos = calc_stats(buf2, spec_samples);

        run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                         conf_pair, PRIME_LINE_COUNT,
                         conf0_arr, 1,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_nonbranch_source_pp,
                              conf_pair, PRIME_LINE_COUNT,
                              conf0_arr, 1,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        conf0_ctrl = calc_stats(buf0, spec_samples);
        conf0_neg = calc_stats(buf1, spec_samples);
        conf0_pos = calc_stats(buf2, spec_samples);

        run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                         conf_pair, PRIME_LINE_COUNT,
                         conf1_arr, 1,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_nonbranch_source_pp,
                              conf_pair, PRIME_LINE_COUNT,
                              conf1_arr, 1,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        conf1_ctrl = calc_stats(buf0, spec_samples);
        conf1_neg = calc_stats(buf1, spec_samples);
        conf1_pos = calc_stats(buf2, spec_samples);

        printf("\n[5] stronger speculative test: indirect source-alias train -> nonbranch victim -> Prime+Probe on T_x set\n");
        printf("  victim         : non-branch addi+ret; architecturally it never jumps to T_x\n");
        printf("  arms           : control(no train), negative(A- low12!=B), positive(A+ low12==B)\n");
        printf("  flush policy   : train predictor first, then ICACHE.IALL, then prime set, then execute victim\n");
        printf("  same-set pair probe\n");
        print_stats_line("pair control", &pair_ctrl);
        print_stats_line("pair negative", &pair_neg);
        print_stats_line("pair positive", &pair_pos);
        printf("    pos-control delta = %.3Lf cycles per %d victim rounds\n",
               pair_pos.mean - pair_ctrl.mean, batch_reps);
        printf("    pos-negative delta = %.3Lf cycles per %d victim rounds\n",
               pair_pos.mean - pair_neg.mean, batch_reps);
        printf("  different-set pair control\n");
        print_stats_line("ctrl control", &ctrlpair_ctrl);
        print_stats_line("ctrl negative", &ctrlpair_neg);
        print_stats_line("ctrl positive", &ctrlpair_pos);
        printf("    pos-control delta = %.3Lf cycles per %d victim rounds\n",
               ctrlpair_pos.mean - ctrlpair_ctrl.mean, batch_reps);
        printf("    pos-negative delta = %.3Lf cycles per %d victim rounds\n",
               ctrlpair_pos.mean - ctrlpair_neg.mean, batch_reps);
        printf("  same-set single-line probes (which way got evicted?)\n");
        print_stats_line("conf0 control", &conf0_ctrl);
        print_stats_line("conf0 negative", &conf0_neg);
        print_stats_line("conf0 positive", &conf0_pos);
        printf("    conf0 pos-control = %.3Lf cycles per %d victim rounds\n",
               conf0_pos.mean - conf0_ctrl.mean, batch_reps);
        printf("    conf0 pos-negative = %.3Lf cycles per %d victim rounds\n",
               conf0_pos.mean - conf0_neg.mean, batch_reps);
        print_stats_line("conf1 control", &conf1_ctrl);
        print_stats_line("conf1 negative", &conf1_neg);
        print_stats_line("conf1 positive", &conf1_pos);
        printf("    conf1 pos-control = %.3Lf cycles per %d victim rounds\n",
               conf1_pos.mean - conf1_ctrl.mean, batch_reps);
        printf("    conf1 pos-negative = %.3Lf cycles per %d victim rounds\n",
               conf1_pos.mean - conf1_neg.mean, batch_reps);
        printf("  interpretation  : if positive slows same-set probes more than negative/control,\n");
        printf("                    while different-set probes stay flat, that supports speculative fetch of T_x during victim.\n");
    }


    {
        const int alias_warmup = 6;
        uint8_t *conf_pair[PRIME_LINE_COUNT] = { ctx.pp.conf_lines[0], ctx.pp.conf_lines[1] };
        uint8_t *ctrl_pair[PRIME_LINE_COUNT] = { ctx.pp.ctrl_lines[0], ctx.pp.ctrl_lines[1] };
        struct stats pair_ctrl;
        struct stats pair_neg;
        struct stats pair_pos;
        struct stats ctrlpair_ctrl;
        struct stats ctrlpair_neg;
        struct stats ctrlpair_pos;

        run_alias_warmup(&ctx, spec_victim_ret_source_pp,
                         conf_pair, PRIME_LINE_COUNT,
                         conf_pair, PRIME_LINE_COUNT,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_ret_source_pp,
                              conf_pair, PRIME_LINE_COUNT,
                              conf_pair, PRIME_LINE_COUNT,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        pair_ctrl = calc_stats(buf0, spec_samples);
        pair_neg = calc_stats(buf1, spec_samples);
        pair_pos = calc_stats(buf2, spec_samples);

        run_alias_warmup(&ctx, spec_victim_ret_source_pp,
                         ctrl_pair, PRIME_LINE_COUNT,
                         ctrl_pair, PRIME_LINE_COUNT,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_ret_source_pp,
                              ctrl_pair, PRIME_LINE_COUNT,
                              ctrl_pair, PRIME_LINE_COUNT,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        ctrlpair_ctrl = calc_stats(buf0, spec_samples);
        ctrlpair_neg = calc_stats(buf1, spec_samples);
        ctrlpair_pos = calc_stats(buf2, spec_samples);

        printf("\n[6] stronger speculative test: indirect source-alias train -> RET victim -> Prime+Probe on T_x set\n");
        printf("  victim         : ret; architecturally it returns to caller and never jumps to T_x\n");
        printf("  arms           : control(no train), negative(A- low12!=B), positive(A+ low12==B)\n");
        printf("  same-set pair probe\n");
        print_stats_line("pair control", &pair_ctrl);
        print_stats_line("pair negative", &pair_neg);
        print_stats_line("pair positive", &pair_pos);
        printf("    pos-control delta = %.3Lf cycles per %d victim rounds\n",
               pair_pos.mean - pair_ctrl.mean, batch_reps);
        printf("    pos-negative delta = %.3Lf cycles per %d victim rounds\n",
               pair_pos.mean - pair_neg.mean, batch_reps);
        printf("  different-set pair control\n");
        print_stats_line("ctrl control", &ctrlpair_ctrl);
        print_stats_line("ctrl negative", &ctrlpair_neg);
        print_stats_line("ctrl positive", &ctrlpair_pos);
        printf("    pos-control delta = %.3Lf cycles per %d victim rounds\n",
               ctrlpair_pos.mean - ctrlpair_ctrl.mean, batch_reps);
        printf("    pos-negative delta = %.3Lf cycles per %d victim rounds\n",
               ctrlpair_pos.mean - ctrlpair_neg.mean, batch_reps);
    }

    if (ctx.cache_fd >= 0)
        close(ctx.cache_fd);
    timer_close(&ctx.timer);
    return 0;
}
