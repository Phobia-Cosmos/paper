#define _GNU_SOURCE

#include <errno.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <setjmp.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

/*
 * 设计说明
 * --------
 * 目标：
 *   以“和 phantom 一样”的方式，在同一个用户进程里完成：
 *     perf_event_open + mmap(perf user page) + ioctl(enable) + rdcycle
 *   然后复刻 grsecurity/c910_article_kernel 的 SLS 死路径 load 观察逻辑。
 *
 * 为什么这样设计：
 *   1. 当前板子上 rdcycle 不是天然可用；必须由 perf 在同进程里真正启用。
 *   2. 之前把 rdcycle 直接放进 kernel module 得到全 0，这并不是正确路径。
 *   3. 本程序把“计时启用”和“victim 执行”和“probe”放进一个用户态进程闭环，
 *      这样才和 phantom / spectre 里的已验证方法一致。
 *
 * main 流程：
 *   1. 打开 perf cycles 并 mmap user page，启用 rdcycle。
 *   2. 做一次 rdcycle/perf read 自检，确认 cycle 真在增长。
 *   3. 分配两条相距 0x1000 的 cache line：target / control。
 *   4. 做 hot/cold calibration，求出 hit threshold。
 *   5. 跑正控，确认 probe 本身能分辨 cache hit / miss。
 *   6. 依次运行四种 victim（jump / jalr，forward / backward）的死路径实验。
 *   7. 额外做一个 btb_flush_like 的附加测试，看看 jump 序列前后是否有总时间差。
 */

static volatile uint64_t g_sink;

static sigjmp_buf g_sigill_env;
static volatile sig_atomic_t g_saw_sigill;

static int g_cycle_fd = -1;
static void *g_cycle_user_page = MAP_FAILED;
static size_t g_cycle_user_page_len;

static int g_calib = 2000;
static int g_trials = 3000;
static int g_rounds = 5;
static int g_btb_probe_reps = 1024;

struct oracle_stats {
    uint64_t total_target_ticks;
    uint64_t total_control_ticks;
    uint64_t target_hits;
    uint64_t control_hits;
};

struct calibration {
    uint64_t hot_mean_x1000;
    uint64_t cold_mean_x1000;
    uint64_t hot_median;
    uint64_t cold_median;
    uint64_t hot_p90;
    uint64_t cold_p90;
    uint64_t threshold;
};

typedef void (*victim_fn_t)(volatile uint64_t *p);

extern void victim_forward_jump(volatile uint64_t *p);
extern void victim_backward_jump(volatile uint64_t *p);
extern void victim_forward_jalr(volatile uint64_t *p);
extern void victim_backward_jalr(volatile uint64_t *p);
extern void btb_flush_like(void);

static void on_sigill(int sig)
{
    (void)sig;
    g_saw_sigill = 1;
    siglongjmp(g_sigill_env, 1);
}

static int try_rdcycle(uint64_t *out)
{
    if (sigsetjmp(g_sigill_env, 1) != 0)
        return -1;
    asm volatile("rdcycle %0" : "=r"(*out));
    return 0;
}

static inline void fence_rw(void)
{
    asm volatile("fence rw,rw" ::: "memory");
}

static inline uint64_t load_u64(volatile uint64_t *p)
{
    uint64_t v;
    asm volatile("ld %0, 0(%1)" : "=r"(v) : "r"(p) : "memory");
    return v;
}

static inline void dcache_civa(void *addr)
{
    asm volatile(
        "xor a7, a7, a7\n"
        "add a7, a7, %0\n"
        ".long 0x278800b\n"
        :
        : "r"(addr)
        : "a7", "memory");
}

static int enable_rdcycle_via_perf_mmap(void)
{
    struct perf_event_attr pe;
    long pg;

    memset(&pe, 0, sizeof(pe));
    pe.type = PERF_TYPE_HARDWARE;
    pe.size = sizeof(pe);
    pe.config = PERF_COUNT_HW_CPU_CYCLES;
    pe.exclude_kernel = 1;
    pe.exclude_hv = 1;
    pe.disabled = 1;

    g_cycle_fd = (int)syscall(SYS_perf_event_open, &pe, 0, -1, -1, 0);
    if (g_cycle_fd < 0) {
        fprintf(stderr, "perf_event_open failed: errno=%d (%s)\n",
                errno, strerror(errno));
        return -1;
    }

    pg = sysconf(_SC_PAGESIZE);
    if (pg <= 0) {
        fprintf(stderr, "sysconf(_SC_PAGESIZE) failed\n");
        return -1;
    }

    g_cycle_user_page_len = (size_t)pg;
    g_cycle_user_page = mmap(NULL, g_cycle_user_page_len, PROT_READ,
                             MAP_SHARED, g_cycle_fd, 0);
    if (g_cycle_user_page == MAP_FAILED) {
        fprintf(stderr, "mmap perf user page failed: errno=%d (%s)\n",
                errno, strerror(errno));
        return -1;
    }

    if (ioctl(g_cycle_fd, PERF_EVENT_IOC_RESET, 0) != 0 ||
        ioctl(g_cycle_fd, PERF_EVENT_IOC_ENABLE, 0) != 0) {
        fprintf(stderr, "ioctl enable perf event failed: errno=%d (%s)\n",
                errno, strerror(errno));
        return -1;
    }

    return 0;
}

static void close_rdcycle_perf(void)
{
    if (g_cycle_fd >= 0)
        (void)ioctl(g_cycle_fd, PERF_EVENT_IOC_DISABLE, 0);
    if (g_cycle_user_page != MAP_FAILED)
        (void)munmap(g_cycle_user_page, g_cycle_user_page_len);
    if (g_cycle_fd >= 0)
        close(g_cycle_fd);
    g_cycle_fd = -1;
    g_cycle_user_page = MAP_FAILED;
    g_cycle_user_page_len = 0;
}

static void verify_rdcycle_path(void)
{
    uint64_t c0 = 0, c1 = 0;
    uint64_t p0 = 0, p1 = 0;

    if (try_rdcycle(&c0) != 0) {
        fprintf(stderr, "rdcycle still unavailable after perf+mmap\n");
        exit(1);
    }

    if (read(g_cycle_fd, &p0, sizeof(p0)) != (ssize_t)sizeof(p0)) {
        perror("perf read before");
        exit(1);
    }

    for (unsigned long i = 0; i < (1UL << 24); i++)
        g_sink += (uint64_t)i ^ (uint64_t)(i << 1);

    if (try_rdcycle(&c1) != 0) {
        fprintf(stderr, "rdcycle failed after workload\n");
        exit(1);
    }

    if (read(g_cycle_fd, &p1, sizeof(p1)) != (ssize_t)sizeof(p1)) {
        perror("perf read after");
        exit(1);
    }

    printf("rdcycle self-check\n");
    printf("  rdcycle_before  = 0x%016" PRIx64 "\n", c0);
    printf("  rdcycle_after   = 0x%016" PRIx64 "\n", c1);
    printf("  rdcycle_delta   = %" PRIu64 "\n", c1 - c0);
    printf("  perf_before     = %" PRIu64 "\n", p0);
    printf("  perf_after      = %" PRIu64 "\n", p1);
    printf("  perf_delta      = %" PRIu64 "\n", p1 - p0);
}

static int cmp_u64(const void *a, const void *b)
{
    const uint64_t x = *(const uint64_t *)a;
    const uint64_t y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static uint64_t probe_ticks(volatile uint64_t *p)
{
    uint64_t t0, t1, v;

    fence_rw();
    t0 = 0;
    t1 = 0;
    if (try_rdcycle(&t0) != 0)
        return 0;
    v = load_u64(p);
    fence_rw();
    if (try_rdcycle(&t1) != 0)
        return 0;
    g_sink += v;
    return t1 - t0;
}

static void record_pair(struct oracle_stats *s,
                        volatile uint64_t *target,
                        volatile uint64_t *control,
                        uint64_t threshold,
                        bool swap_order)
{
    uint64_t dt, dc;

    if (!swap_order) {
        dt = probe_ticks(target);
        dc = probe_ticks(control);
    } else {
        dc = probe_ticks(control);
        dt = probe_ticks(target);
    }

    s->total_target_ticks += dt;
    s->total_control_ticks += dc;
    if (dt <= threshold)
        s->target_hits++;
    if (dc <= threshold)
        s->control_hits++;
}

static void run_calibration(volatile uint64_t *line, struct calibration *out)
{
    uint64_t *hot = calloc((size_t)g_calib, sizeof(*hot));
    uint64_t *cold = calloc((size_t)g_calib, sizeof(*cold));
    uint64_t hot_sum = 0, cold_sum = 0;

    if (!hot || !cold) {
        fprintf(stderr, "calibration alloc failed\n");
        exit(1);
    }

    for (int i = 0; i < g_calib; i++) {
        g_sink += load_u64(line);
        hot[i] = probe_ticks(line);
        dcache_civa((void *)line);
        cold[i] = probe_ticks(line);
        hot_sum += hot[i];
        cold_sum += cold[i];
    }

    qsort(hot, (size_t)g_calib, sizeof(*hot), cmp_u64);
    qsort(cold, (size_t)g_calib, sizeof(*cold), cmp_u64);

    out->hot_mean_x1000 = (hot_sum * 1000ULL) / (uint64_t)g_calib;
    out->cold_mean_x1000 = (cold_sum * 1000ULL) / (uint64_t)g_calib;
    out->hot_median = hot[g_calib / 2];
    out->cold_median = cold[g_calib / 2];
    out->hot_p90 = hot[(g_calib * 90) / 100];
    out->cold_p90 = cold[(g_calib * 90) / 100];
    out->threshold = (out->hot_median + out->cold_median) / 2;

    free(hot);
    free(cold);
}

static void print_stats(const char *label, const struct oracle_stats *s, int n)
{
    const int64_t hit_delta = (int64_t)s->target_hits - (int64_t)s->control_hits;
    const int64_t tick_delta = (int64_t)s->total_control_ticks - (int64_t)s->total_target_ticks;
    const int64_t delta_ticks_x1000 = (tick_delta * 1000LL) / n;
    const int64_t delta_hits_x1000 = (hit_delta * 100000LL) / n;
    const uint64_t target_mean_x1000 = (s->total_target_ticks * 1000ULL) / (uint64_t)n;
    const uint64_t control_mean_x1000 = (s->total_control_ticks * 1000ULL) / (uint64_t)n;
    const uint64_t target_hit_x1000 = (s->target_hits * 100000ULL) / (uint64_t)n;
    const uint64_t control_hit_x1000 = (s->control_hits * 100000ULL) / (uint64_t)n;
    const uint64_t target_mean_int = target_mean_x1000 / 1000ULL;
    const uint64_t target_mean_frac = target_mean_x1000 % 1000ULL;
    const uint64_t control_mean_int = control_mean_x1000 / 1000ULL;
    const uint64_t control_mean_frac = control_mean_x1000 % 1000ULL;
    const uint64_t target_hit_int = target_hit_x1000 / 1000ULL;
    const uint64_t target_hit_frac = target_hit_x1000 % 1000ULL;
    const uint64_t control_hit_int = control_hit_x1000 / 1000ULL;
    const uint64_t control_hit_frac = control_hit_x1000 % 1000ULL;
    const int64_t delta_ticks_abs = (delta_ticks_x1000 < 0) ? -delta_ticks_x1000 : delta_ticks_x1000;
    const int64_t delta_hits_abs = (delta_hits_x1000 < 0) ? -delta_hits_x1000 : delta_hits_x1000;
    const int64_t delta_ticks_int = delta_ticks_abs / 1000LL;
    const int64_t delta_ticks_frac = delta_ticks_abs % 1000LL;
    const int64_t delta_hits_int = delta_hits_abs / 1000LL;
    const int64_t delta_hits_frac = delta_hits_abs % 1000LL;

    printf("%s\n", label);
    printf("  target_mean_cycles = %" PRIu64 ".%03" PRIu64 "\n",
           target_mean_int, target_mean_frac);
    printf("  control_mean_cycles= %" PRIu64 ".%03" PRIu64 "\n",
           control_mean_int, control_mean_frac);
    printf("  target_hit_rate    = %" PRIu64 ".%03" PRIu64 "%%\n",
           target_hit_int, target_hit_frac);
    printf("  control_hit_rate   = %" PRIu64 ".%03" PRIu64 "%%\n",
           control_hit_int, control_hit_frac);
    printf("  delta_mean_cycles  = %s%" PRIi64 ".%03" PRIi64 "\n",
           (delta_ticks_x1000 < 0) ? "-" : "",
           delta_ticks_int,
           delta_ticks_frac);
    printf("  delta_hit_rate     = %s%" PRIi64 ".%03" PRIi64 "%%\n",
           (delta_hits_x1000 < 0) ? "-" : "",
           delta_hits_int,
           delta_hits_frac);
}

static void run_positive_control(const char *label,
                                 volatile uint64_t *target,
                                 volatile uint64_t *control,
                                 uint64_t threshold,
                                 struct oracle_stats *out)
{
    memset(out, 0, sizeof(*out));
    for (int i = 0; i < g_trials; i++) {
        dcache_civa((void *)target);
        dcache_civa((void *)control);
        g_sink += load_u64(target);
        g_sink += load_u64(target);
        g_sink += load_u64(target);
        g_sink += load_u64(target);
        record_pair(out, target, control, threshold, (i & 1) != 0);
    }
    print_stats(label, out, g_trials);
}

static void run_branch_test(const char *label,
                            victim_fn_t victim,
                            volatile uint64_t *target,
                            volatile uint64_t *control,
                            uint64_t threshold,
                            bool do_flush_like,
                            struct oracle_stats *out);

static uint64_t btb_probe_once(int reps);

static void run_btb_flush_feasibility(void)
{
    uint64_t trained_total = 0, flushed_total = 0;

    for (int r = 0; r < g_rounds; r++) {
        const uint64_t t_train = btb_probe_once(g_btb_probe_reps);
        btb_flush_like();
        const uint64_t t_flush = btb_probe_once(g_btb_probe_reps);
        const uint64_t train_per_x1000 = (t_train * 1000ULL) / (uint64_t)g_btb_probe_reps;
        const uint64_t flush_per_x1000 = (t_flush * 1000ULL) / (uint64_t)g_btb_probe_reps;
        const uint64_t train_per_int = train_per_x1000 / 1000ULL;
        const uint64_t train_per_frac = train_per_x1000 % 1000ULL;
        const uint64_t flush_per_int = flush_per_x1000 / 1000ULL;
        const uint64_t flush_per_frac = flush_per_x1000 % 1000ULL;
        trained_total += t_train;
        flushed_total += t_flush;
        printf("BTB-flush-feasibility round=%d trained=%" PRIu64 " flushed=%" PRIu64
               " per_call_train=%" PRIu64 ".%03" PRIu64
               " per_call_flush=%" PRIu64 ".%03" PRIu64 "\n",
               r,
               t_train,
               t_flush,
               train_per_int,
               train_per_frac,
               flush_per_int,
               flush_per_frac);
    }

    printf("BTB-flush-feasibility aggregate trained=%" PRIu64
           " flushed=%" PRIu64 " diff=%" PRIi64 "\n",
           trained_total, flushed_total, (int64_t)flushed_total - (int64_t)trained_total);
}

static void run_branch_test(const char *label,
                            victim_fn_t victim,
                            volatile uint64_t *target,
                            volatile uint64_t *control,
                            uint64_t threshold,
                            bool do_flush_like,
                            struct oracle_stats *out)
{
    memset(out, 0, sizeof(*out));
    for (int i = 0; i < g_trials; i++) {
        dcache_civa((void *)target);
        dcache_civa((void *)control);
        if (do_flush_like)
            btb_flush_like();
        victim(target);
        record_pair(out, target, control, threshold, (i & 1) != 0);
    }
    print_stats(label, out, g_trials);
}

static uint64_t btb_probe_once(int reps)
{
    uint64_t t0 = 0, t1 = 0;

    if (try_rdcycle(&t0) != 0)
        return 0;
    for (int i = 0; i < reps; i++)
        victim_forward_jump((volatile uint64_t *)&g_sink);
    if (try_rdcycle(&t1) != 0)
        return 0;
    return t1 - t0;
}

static void try_pin_cpu0(void)
{
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(0, &set);
    (void)sched_setaffinity(0, sizeof(set), &set);
}

static void try_realtime(void)
{
    struct sched_param sp;
    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 80;
    (void)sched_setscheduler(0, SCHED_FIFO, &sp);
}

static void try_nice(void)
{
    (void)setpriority(PRIO_PROCESS, 0, -20);
}

static void parse_args(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--calib") == 0 && i + 1 < argc) {
            g_calib = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--trials") == 0 && i + 1 < argc) {
            g_trials = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--rounds") == 0 && i + 1 < argc) {
            g_rounds = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--btb-probe-reps") == 0 && i + 1 < argc) {
            g_btb_probe_reps = atoi(argv[++i]);
        } else {
            fprintf(stderr,
                    "usage: %s [--calib N] [--trials N] [--rounds N] [--btb-probe-reps N]\n",
                    argv[0]);
            exit(1);
        }
    }
}

int main(int argc, char **argv)
{
    struct sigaction sa;
    void *pages;
    volatile uint64_t *line_a;
    volatile uint64_t *line_b;
    struct calibration cal;
    struct oracle_stats st;

    parse_args(argc, argv);

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_sigill;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGILL, &sa, NULL);

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if (enable_rdcycle_via_perf_mmap() != 0)
        return 1;

    verify_rdcycle_path();

    pages = mmap(NULL, 8192, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (pages == MAP_FAILED) {
        perror("mmap pages");
        close_rdcycle_perf();
        return 1;
    }

    memset(pages, 0, 8192);
    line_a = (volatile uint64_t *)((char *)pages + 0x40);
    line_b = (volatile uint64_t *)((char *)pages + 0x1040);
    *line_a = 0x1111111111111111ULL;
    *line_b = 0x2222222222222222ULL;

    printf("config calib=%d trials=%d rounds=%d btb_probe_reps=%d\n",
           g_calib, g_trials, g_rounds, g_btb_probe_reps);
    printf("line_a=%p set=%lu line_b=%p set=%lu\n",
           (void *)line_a, (((uintptr_t)line_a) >> 6) & 0x3fUL,
           (void *)line_b, (((uintptr_t)line_b) >> 6) & 0x3fUL);

    run_calibration(line_a, &cal);
    {
        const uint64_t hot_mean_int = cal.hot_mean_x1000 / 1000ULL;
        const uint64_t hot_mean_frac = cal.hot_mean_x1000 % 1000ULL;
        const uint64_t cold_mean_int = cal.cold_mean_x1000 / 1000ULL;
        const uint64_t cold_mean_frac = cal.cold_mean_x1000 % 1000ULL;
    printf("calibration hot_mean=%" PRIu64 ".%03" PRIu64
           " cold_mean=%" PRIu64 ".%03" PRIu64
           " hot_median=%" PRIu64 " cold_median=%" PRIu64
           " hot_p90=%" PRIu64 " cold_p90=%" PRIu64
           " threshold=%" PRIu64 "\n",
           hot_mean_int, hot_mean_frac,
           cold_mean_int, cold_mean_frac,
           cal.hot_median, cal.cold_median, cal.hot_p90, cal.cold_p90, cal.threshold);
    }

    for (int r = 0; r < g_rounds; r++) {
        printf("===== round %d/%d =====\n", r + 1, g_rounds);
        run_positive_control("positive control load A / probe A,B", line_a, line_b, cal.threshold, &st);
        run_positive_control("positive control load B / probe B,A", line_b, line_a, cal.threshold, &st);
        run_branch_test("forward direct jump (no flush-like)", victim_forward_jump, line_a, line_b, cal.threshold, false, &st);
        run_branch_test("forward direct jump (with flush-like)", victim_forward_jump, line_a, line_b, cal.threshold, true, &st);
        run_branch_test("backward direct jump (no flush-like)", victim_backward_jump, line_a, line_b, cal.threshold, false, &st);
        run_branch_test("backward direct jump (with flush-like)", victim_backward_jump, line_a, line_b, cal.threshold, true, &st);
        run_branch_test("forward jalr (no flush-like)", victim_forward_jalr, line_a, line_b, cal.threshold, false, &st);
        run_branch_test("forward jalr (with flush-like)", victim_forward_jalr, line_a, line_b, cal.threshold, true, &st);
        run_branch_test("backward jalr (no flush-like)", victim_backward_jalr, line_a, line_b, cal.threshold, false, &st);
        run_branch_test("backward jalr (with flush-like)", victim_backward_jalr, line_a, line_b, cal.threshold, true, &st);
    }

    run_btb_flush_feasibility();

    printf("done sink=%" PRIu64 "\n", g_sink);
    munmap(pages, 8192);
    close_rdcycle_perf();
    return 0;
}

__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".align 6\n"
".global victim_forward_jump\n"
".type victim_forward_jump, @function\n"
"victim_forward_jump:\n"
"  j 1f\n"
"  ld t0, 0(a0)\n"
"1:\n"
"  ret\n"
"\n"
".align 6\n"
".global victim_backward_jump\n"
".type victim_backward_jump, @function\n"
"victim_backward_jump:\n"
"  j 2f\n"
"1:\n"
"  ret\n"
".align 6\n"
"2:\n"
"  j 1b\n"
"  ld t0, 0(a0)\n"
"\n"
".align 6\n"
".global victim_forward_jalr\n"
".type victim_forward_jalr, @function\n"
"victim_forward_jalr:\n"
"  la a1, 1f\n"
"  jalr zero, a1, 0\n"
"  ld t0, 0(a0)\n"
"1:\n"
"  ret\n"
"\n"
".align 6\n"
".global victim_backward_jalr\n"
".type victim_backward_jalr, @function\n"
"victim_backward_jalr:\n"
"  j 2f\n"
"1:\n"
"  ret\n"
".align 6\n"
"2:\n"
"  la a1, 1b\n"
"  jalr zero, a1, 0\n"
"  ld t0, 0(a0)\n"
"\n"
".align 6\n"
".global btb_flush_like\n"
".type btb_flush_like, @function\n"
"btb_flush_like:\n"
"  .rept 1024\n"
"    j 3f\n"
"    .rept 15\n"
"      .word 0x00000013\n"
"    .endr\n"
"3:\n"
"    j 4f\n"
"    .rept 15\n"
"      .word 0x00000013\n"
"    .endr\n"
"4:\n"
"    .word 0x00000013\n"
"  .endr\n"
"  ret\n"
"\n"
".option pop\n"
);
