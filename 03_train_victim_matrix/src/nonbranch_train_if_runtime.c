#define _GNU_SOURCE

#include "cache_ops_abi.h"
#include "nonbranch_train_if_runtime.h"
#include "timer_backend.h"

#include <fcntl.h>
#include <linux/perf_event.h>
#include <math.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifdef __riscv

typedef uint64_t (*btb_stub_fn)(uint64_t);

extern const uint64_t btb_stub_count;
extern btb_stub_fn btb_stub_table[];

static volatile uint64_t g_sink;

struct stats {
    uint64_t min;
    uint64_t p50;
    uint64_t p90;
    uint64_t p99;
    uint64_t max;
    long double mean;
    long double stddev;
};

struct case_result {
    struct stats control;
    struct stats attack;
};

enum perf_metric_id {
    PERF_METRIC_CPU_CYCLES = 0,
    PERF_METRIC_INSTRUCTIONS,
    PERF_METRIC_BRANCHES,
    PERF_METRIC_BRANCH_MISSES,
    PERF_METRIC_L1I_READS,
    PERF_METRIC_L1I_READ_MISSES,
    PERF_METRIC_COUNT,
};

struct perf_sample {
    uint64_t values[PERF_METRIC_COUNT];
};

// TODO：这个结构体的作用是什么 内部的各个字段作用都是什么？
struct perf_probe_ctx {
    int fd[PERF_METRIC_COUNT];
    int available[PERF_METRIC_COUNT];
    int available_count;
};

struct perf_case_result {
    int available[PERF_METRIC_COUNT];
    struct stats control[PERF_METRIC_COUNT];
    struct stats attack[PERF_METRIC_COUNT];
};

struct region_geom {
    const char *name;
    uintptr_t start;
    uintptr_t end;
    uintptr_t line_base;
    size_t bytes;
    unsigned first_set;
    unsigned last_set;
    unsigned pkt_idx;
    unsigned offset;
    unsigned line_count;
};

#define ICACHE_PRIME_STUBS 6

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
    long double var = 0.0L;

    st.min = UINT64_MAX;
    st.max = 0;

    for (int i = 0; i < n; i++) {
        if (arr[i] < st.min)
            st.min = arr[i];
        if (arr[i] > st.max)
            st.max = arr[i];
        sum += (long double)arr[i];
    }

    st.mean = sum / (long double)n;

    for (int i = 0; i < n; i++) {
        const long double d = (long double)arr[i] - st.mean;
        var += d * d;
    }

    var /= (long double)n;
    st.stddev = sqrtl(var);

    qsort(arr, (size_t)n, sizeof(arr[0]), cmp_u64);
    st.p50 = arr[n / 2];
    st.p90 = arr[(n * 90) / 100];
    st.p99 = arr[(n * 99) / 100];

    return st;
}

static const char *perf_metric_name(enum perf_metric_id metric)
{
    switch (metric) {
    case PERF_METRIC_CPU_CYCLES:
        return "cpu_cycles";
    case PERF_METRIC_INSTRUCTIONS:
        return "instructions";
    case PERF_METRIC_BRANCHES:
        return "branches";
    case PERF_METRIC_BRANCH_MISSES:
        return "branch_misses";
    case PERF_METRIC_L1I_READS:
        return "l1i_read_access";
    case PERF_METRIC_L1I_READ_MISSES:
        return "l1i_read_miss";
    case PERF_METRIC_COUNT:
    default:
        return "unknown";
    }
}

static uint64_t sanitize_perf_counter_value(uint64_t raw)
{
    /*
     * On this C910 board, direct perf_event_open reads may expose a synthetic
     * flag in bit 63 while the low bits still carry the useful count. Clearing
     * that bit avoids fake 2^63-sized outliers in the corroboration pass.
     */
    return raw & ~(1ull << 63);
}

static long perf_event_open_local(struct perf_event_attr *attr)
{
    return syscall(SYS_perf_event_open, attr, 0, -1, -1, 0);
}

static int open_perf_hw_counter(uint64_t config)
{
    struct perf_event_attr attr;

    memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = PERF_TYPE_HARDWARE;
    attr.config = config;
    attr.disabled = 1;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;
    attr.exclude_idle = 1;

    return (int)perf_event_open_local(&attr);
}

static int open_perf_hw_cache_counter(uint64_t cache_id, uint64_t op_id, uint64_t result_id)
{
    struct perf_event_attr attr;

    memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = PERF_TYPE_HW_CACHE;
    attr.config = cache_id | (op_id << 8) | (result_id << 16);
    attr.disabled = 1;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;
    attr.exclude_idle = 1;

    return (int)perf_event_open_local(&attr);
}

static int open_perf_metric_fd(enum perf_metric_id metric)
{
    switch (metric) {
    case PERF_METRIC_CPU_CYCLES:
        return open_perf_hw_counter(PERF_COUNT_HW_CPU_CYCLES);
    case PERF_METRIC_INSTRUCTIONS:
        return open_perf_hw_counter(PERF_COUNT_HW_INSTRUCTIONS);
    case PERF_METRIC_BRANCHES:
        return open_perf_hw_counter(PERF_COUNT_HW_BRANCH_INSTRUCTIONS);
    case PERF_METRIC_BRANCH_MISSES:
        return open_perf_hw_counter(PERF_COUNT_HW_BRANCH_MISSES);
    case PERF_METRIC_L1I_READS:
        return open_perf_hw_cache_counter(PERF_COUNT_HW_CACHE_L1I,
                                          PERF_COUNT_HW_CACHE_OP_READ,
                                          PERF_COUNT_HW_CACHE_RESULT_ACCESS);
    case PERF_METRIC_L1I_READ_MISSES:
        return open_perf_hw_cache_counter(PERF_COUNT_HW_CACHE_L1I,
                                          PERF_COUNT_HW_CACHE_OP_READ,
                                          PERF_COUNT_HW_CACHE_RESULT_MISS);
    case PERF_METRIC_COUNT:
    default:
        return -1;
    }
}

static void perf_probe_init(struct perf_probe_ctx *ctx)
{
    if (!ctx)
        return;

    memset(ctx, 0, sizeof(*ctx));
    for (int i = 0; i < PERF_METRIC_COUNT; i++)
        ctx->fd[i] = -1;

    for (int i = 0; i < PERF_METRIC_COUNT; i++) {
        int fd = open_perf_metric_fd((enum perf_metric_id)i);

        if (fd < 0)
            continue;
        close(fd);
        ctx->available[i] = 1;
        ctx->available_count++;
    }
}

static void perf_probe_close(struct perf_probe_ctx *ctx)
{
    if (!ctx)
        return;

    for (int i = 0; i < PERF_METRIC_COUNT; i++) {
        if (ctx->fd[i] >= 0)
            close(ctx->fd[i]);
        ctx->fd[i] = -1;
        ctx->available[i] = 0;
    }

    ctx->available_count = 0;
}

static uint64_t perf_metric_max_reasonable(enum perf_metric_id metric, int scenario_rounds)
{
    switch (metric) {
    case PERF_METRIC_CPU_CYCLES:
        return 1000000ull * (uint64_t)scenario_rounds;
    case PERF_METRIC_INSTRUCTIONS:
        return 10000ull * (uint64_t)scenario_rounds;
    case PERF_METRIC_BRANCHES:
    case PERF_METRIC_BRANCH_MISSES:
    case PERF_METRIC_L1I_READS:
    case PERF_METRIC_L1I_READ_MISSES:
        return 1000ull * (uint64_t)scenario_rounds;
    case PERF_METRIC_COUNT:
    default:
        return UINT64_MAX;
    }
}

static enum timer_backend parse_timer_backend(const char *name, int *ok)
{
    if (ok)
        *ok = 1;

    if (!name || strcmp(name, "auto") == 0)
        return (enum timer_backend)-1;
    if (strcmp(name, "rdcycle") == 0)
        return TIMER_RDCYCLE;
    if (strcmp(name, "perf") == 0 || strcmp(name, "perf_event_cpu_cycles") == 0)
        return TIMER_PERF_CYCLES;
    if (strcmp(name, "rdtime") == 0)
        return TIMER_RDTIME;
    if (strcmp(name, "clock") == 0 || strcmp(name, "clock_monotonic_raw") == 0)
        return TIMER_CLOCK_MONO_RAW;

    if (ok)
        *ok = 0;
    return (enum timer_backend)-1;
}

static int timer_init_from_choice(struct timer_ctx *timer, enum timer_backend choice)
{
    if ((int)choice < 0)
        return timer_init(timer);
    return timer_init_preferred(timer, choice);
}

static struct region_geom describe_region(const char *name, uintptr_t start, size_t bytes)
{
    struct region_geom g;
    uintptr_t last_addr;

    memset(&g, 0, sizeof(g));
    g.name = name;
    g.start = start;
    g.bytes = bytes;
    g.end = start + bytes;
    g.line_base = start & ~(uintptr_t)0x3fU;
    g.offset = (unsigned)(start & 0x3fU);
    g.pkt_idx = (unsigned)((start >> 4) & 0x3U);
    g.first_set = (unsigned)((start >> 6) & 0x1ffU);
    last_addr = g.end ? (g.end - 1) : g.start;
    g.last_set = (unsigned)((last_addr >> 6) & 0x1ffU);
    g.line_count = (unsigned)(((g.end - g.line_base) + 63U) / 64U);
    return g;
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

static int open_cache_ops(void)
{
    int fd = open("/dev/cache_ops", O_RDWR);
    if (fd < 0)
        return -1;
    return fd;
}

static int pick_icache_prime_stubs(unsigned set_idx, size_t *out, size_t need)
{
    const size_t n = (size_t)btb_stub_count;
    size_t found = 0;

    for (size_t i = 0; i < n && found < need; i++) {
        uintptr_t a = (uintptr_t)btb_stub_table[i];
        if (((a >> 6) & 0x1ffU) != set_idx)
            continue;
        out[found++] = i;
    }

    return (int)found;
}

static void prime_icache_with_stubs(const size_t *prime_stubs, size_t prime_n)
{
    uint64_t x = 1;

    for (int pass = 0; pass < 4; pass++) {
        for (size_t i = 0; i < prime_n; i++)
            x = btb_stub_table[prime_stubs[i]](x);
    }

    g_sink ^= x;
}

static const char *prepare_icache(int cache_fd, const size_t *prime_stubs, size_t prime_n)
{
    if (cache_fd >= 0) {
        (void)ioctl(cache_fd, CACHE_OP_ICACHE_IALL, 0);
        asm volatile("fence rw,rw" ::: "memory");
        return "iiall";
    }

    prime_icache_with_stubs(prime_stubs, prime_n);
    asm volatile("fence rw,rw" ::: "memory");
    return "set_prime";
}

static void print_addr_info(const char *name, const void *p)
{
    uintptr_t a = (uintptr_t)p;
    unsigned set_idx = (unsigned)((a >> 6) & 0x1ffU);
    unsigned pkt_idx = (unsigned)((a >> 4) & 0x3U);
    unsigned off = (unsigned)(a & 0x3fU);

    printf("%-24s 0x%016llx  set=%3u pkt=%u off=%2u\n",
           name,
           (unsigned long long)a,
           set_idx,
           pkt_idx,
           off);
}

static void print_region_info(const struct region_geom *g)
{
    printf("%-24s start=0x%016llx end=0x%016llx bytes=%4zu lines=%u sets=%u..%u pkt=%u off=%u\n",
           g->name,
           (unsigned long long)g->start,
           (unsigned long long)g->end,
           g->bytes,
           g->line_count,
           g->first_set,
           g->last_set,
           g->pkt_idx,
           g->offset);
}

static uint64_t measure_probe_once(const struct timer_ctx *timer, if_trace_fn_t probe)
{
    uint64_t x = 1;
    const uint64_t t0 = timer_read(timer);
    x = probe(x);
    const uint64_t t1 = timer_read(timer);
    g_sink += x;
    return t1 - t0;
}

static void measure_probe_perf_once(const struct perf_probe_ctx *perf, if_trace_fn_t probe,
                                    struct perf_sample *sample)
{
    int fd[PERF_METRIC_COUNT];
    uint64_t x = 1;

    if (!perf || perf->available_count <= 0 || !sample) {
        if (sample)
            memset(sample, 0, sizeof(*sample));
        x = probe(x);
        g_sink += x;
        return;
    }

    memset(sample, 0, sizeof(*sample));
    for (int i = 0; i < PERF_METRIC_COUNT; i++) {
        fd[i] = -1;
        if (!perf->available[i])
            continue;
        fd[i] = open_perf_metric_fd((enum perf_metric_id)i);
        if (fd[i] < 0)
            continue;
        (void)ioctl(fd[i], PERF_EVENT_IOC_RESET, 0);
        (void)ioctl(fd[i], PERF_EVENT_IOC_ENABLE, 0);
    }

    x = probe(x);

    for (int i = 0; i < PERF_METRIC_COUNT; i++) {
        uint64_t v = 0;

        if (fd[i] < 0)
            continue;
        (void)ioctl(fd[i], PERF_EVENT_IOC_DISABLE, 0);
        if (read(fd[i], &v, sizeof(v)) == (ssize_t)sizeof(v))
            sample->values[i] = sanitize_perf_counter_value(v);
        close(fd[i]);
    }

    g_sink += x;
}

static uint64_t run_once(const struct nonbranch_train_if_case *desc,
                         const struct timer_ctx *timer,
                         int cache_fd,
                         const size_t *prime_stubs,
                         size_t prime_n,
                         int do_training,
                         int train_reps,
                         int scenario_rounds)
{
    uint64_t total = 0;

    for (int r = 0; r < scenario_rounds; r++) {
        uint64_t x = 1;

        if (do_training) {
            for (int i = 0; i < train_reps; i++)
                x = desc->train_entry(x);
        }

        (void)prepare_icache(cache_fd, prime_stubs, prime_n);
        x = desc->victim_entry(x);
        asm volatile("fence rw,rw" ::: "memory");
        g_sink ^= x;
        total += measure_probe_once(timer, desc->probe_entry);
    }

    return total;
}

static void run_warmup(const struct nonbranch_train_if_case *desc,
                       const struct timer_ctx *timer,
                       int cache_fd,
                       const size_t *prime_stubs,
                       size_t prime_n,
                       int warmup,
                       int train_reps,
                       int scenario_rounds)
{
    for (int i = 0; i < warmup; i++) {
        (void)run_once(desc, timer, cache_fd, prime_stubs, prime_n, 0,
                       train_reps, scenario_rounds);
        (void)run_once(desc, timer, cache_fd, prime_stubs, prime_n, 1,
                       train_reps, scenario_rounds);
    }
}

static void collect_case(const struct nonbranch_train_if_case *desc,
                         const struct timer_ctx *timer,
                         int cache_fd,
                         const size_t *prime_stubs,
                         size_t prime_n,
                         int samples,
                         int train_reps,
                         int scenario_rounds,
                         struct case_result *out)
{
    uint64_t *ctrl_arr = (uint64_t *)calloc((size_t)samples, sizeof(*ctrl_arr));
    uint64_t *atk_arr = (uint64_t *)calloc((size_t)samples, sizeof(*atk_arr));

    if (!ctrl_arr || !atk_arr) {
        fprintf(stderr, "calloc failed\n");
        free(ctrl_arr);
        free(atk_arr);
        exit(1);
    }

    for (int i = 0; i < samples; i++) {
        if ((i & 1) == 0) {
            ctrl_arr[i] = run_once(desc, timer, cache_fd, prime_stubs, prime_n, 0,
                                   train_reps, scenario_rounds);
            atk_arr[i] = run_once(desc, timer, cache_fd, prime_stubs, prime_n, 1,
                                  train_reps, scenario_rounds);
        } else {
            atk_arr[i] = run_once(desc, timer, cache_fd, prime_stubs, prime_n, 1,
                                  train_reps, scenario_rounds);
            ctrl_arr[i] = run_once(desc, timer, cache_fd, prime_stubs, prime_n, 0,
                                   train_reps, scenario_rounds);
        }
    }

    out->control = calc_stats(ctrl_arr, samples);
    out->attack = calc_stats(atk_arr, samples);

    free(ctrl_arr);
    free(atk_arr);
}

static void collect_perf_case(const struct nonbranch_train_if_case *desc,
                              const struct perf_probe_ctx *perf,
                              int cache_fd,
                              const size_t *prime_stubs,
                              size_t prime_n,
                              int samples,
                              int train_reps,
                              int scenario_rounds,
                              struct perf_case_result *out)
{
    uint64_t *ctrl_arr[PERF_METRIC_COUNT];
    uint64_t *atk_arr[PERF_METRIC_COUNT];

    memset(ctrl_arr, 0, sizeof(ctrl_arr));
    memset(atk_arr, 0, sizeof(atk_arr));
    memset(out, 0, sizeof(*out));

    if (!perf || perf->available_count <= 0)
        return;

    for (int m = 0; m < PERF_METRIC_COUNT; m++) {
        if (!perf->available[m])
            continue;
        ctrl_arr[m] = (uint64_t *)calloc((size_t)samples, sizeof(*ctrl_arr[m]));
        atk_arr[m] = (uint64_t *)calloc((size_t)samples, sizeof(*atk_arr[m]));
        if (!ctrl_arr[m] || !atk_arr[m]) {
            fprintf(stderr, "calloc failed for perf metric %s\n",
                    perf_metric_name((enum perf_metric_id)m));
            for (int j = 0; j < PERF_METRIC_COUNT; j++) {
                free(ctrl_arr[j]);
                free(atk_arr[j]);
            }
            exit(1);
        }
        out->available[m] = 1;
    }

    for (int i = 0; i < samples; i++) {
        struct perf_sample ctrl;
        struct perf_sample atk;
        uint64_t x = 1;

        if ((i & 1) == 0) {
            (void)prepare_icache(cache_fd, prime_stubs, prime_n);
            x = desc->victim_entry(x);
            asm volatile("fence rw,rw" ::: "memory");
            g_sink ^= x;
            measure_probe_perf_once(perf, desc->probe_entry, &ctrl);

            x = 1;
            for (int t = 0; t < train_reps; t++)
                x = desc->train_entry(x);
            (void)prepare_icache(cache_fd, prime_stubs, prime_n);
            x = desc->victim_entry(x);
            asm volatile("fence rw,rw" ::: "memory");
            g_sink ^= x;
            measure_probe_perf_once(perf, desc->probe_entry, &atk);
        } else {
            for (int t = 0; t < train_reps; t++)
                x = desc->train_entry(x);
            (void)prepare_icache(cache_fd, prime_stubs, prime_n);
            x = desc->victim_entry(x);
            asm volatile("fence rw,rw" ::: "memory");
            g_sink ^= x;
            measure_probe_perf_once(perf, desc->probe_entry, &atk);

            x = 1;
            (void)prepare_icache(cache_fd, prime_stubs, prime_n);
            x = desc->victim_entry(x);
            asm volatile("fence rw,rw" ::: "memory");
            g_sink ^= x;
            measure_probe_perf_once(perf, desc->probe_entry, &ctrl);
        }

        for (int m = 0; m < PERF_METRIC_COUNT; m++) {
            if (!out->available[m])
                continue;
            ctrl_arr[m][i] = ctrl.values[m];
            atk_arr[m][i] = atk.values[m];
        }
    }

    for (int m = 0; m < PERF_METRIC_COUNT; m++) {
        uint64_t max_reasonable;
        int sane = 1;

        if (!out->available[m])
            continue;
        max_reasonable = perf_metric_max_reasonable((enum perf_metric_id)m, scenario_rounds);
        for (int i = 0; i < samples; i++) {
            if (ctrl_arr[m][i] > max_reasonable || atk_arr[m][i] > max_reasonable) {
                sane = 0;
                break;
            }
        }
        if (!sane) {
            out->available[m] = 0;
            free(ctrl_arr[m]);
            free(atk_arr[m]);
            continue;
        }
        out->control[m] = calc_stats(ctrl_arr[m], samples);
        out->attack[m] = calc_stats(atk_arr[m], samples);
        free(ctrl_arr[m]);
        free(atk_arr[m]);
    }
}

static void print_pretty(const struct nonbranch_train_if_case *desc,
                         const struct timer_ctx *timer,
                         const char *timer_request,
                         const char *prepare_mode,
                         const size_t *prime_stubs,
                         size_t prime_n,
                         int samples,
                         int perf_samples,
                         int warmup,
                         int train_reps,
                         int scenario_rounds,
                         int perf_scenario_rounds,
                         const struct case_result *res,
                         const struct perf_case_result *perf_res)
{
    const long double delta = res->control.mean - res->attack.mean;
    const long double ratio = (res->control.mean > 0.0L) ?
        (res->attack.mean / res->control.mean) : 0.0L;
    const uintptr_t train_src = (uintptr_t)desc->train_source;
    const uintptr_t victim_src = (uintptr_t)desc->victim_source;
    const uintptr_t probe = (uintptr_t)desc->probe_target;
    const struct region_geom probe_region =
        describe_region("probe region", probe, desc->probe_bytes + 4U);

    printf("============================================================\n");
    printf("  %s\n", desc->title);
    printf("============================================================\n");
    printf("timer request : %s\n", timer_request);
    printf("timer backend : %s\n", timer->name);
    printf("icache prep   : %s\n", prepare_mode);
    printf("perf note     : clears PMU bit63 flag on raw perf_event reads\n");
    printf("samples       : %d\n", samples);
    printf("perf samples  : %d\n", perf_samples);
    printf("warmup        : %d\n", warmup);
    printf("train reps    : %d\n", train_reps);
    printf("scenario reps : %d\n", scenario_rounds);
    printf("perf scenario : %d\n", perf_scenario_rounds);
    printf("probe body    : %zu bytes\n", desc->probe_bytes);
    printf("\n");
    printf("[Case Notes]\n");
    printf("train         : %s\n", desc->train_note);
    printf("victim        : %s\n", desc->victim_note);
    printf("probe         : %s\n", desc->probe_note);
    printf("\n");
    printf("[Address Layout]\n");
    print_addr_info("train_source(A)", desc->train_source);
    if (desc->victim_entry_addr && desc->victim_entry_addr != desc->victim_source)
        print_addr_info("victim_entry(exec)", desc->victim_entry_addr);
    print_addr_info("victim_source(B)", desc->victim_source);
    if (desc->victim_arch_target)
        print_addr_info("victim_arch_target", desc->victim_arch_target);
    print_addr_info("probe_target(F)", desc->probe_target);
    printf("A/B low12 match         %s\n",
           (((train_src ^ victim_src) & 0xfffU) == 0U) ? "yes" : "no");
    printf("A source line offset    %llu\n",
           (unsigned long long)(train_src & 0x3fU));
    printf("B source line offset    %llu\n",
           (unsigned long long)(victim_src & 0x3fU));
    printf("B->F bytes              %lld\n",
           (long long)(probe - victim_src));
    if (desc->victim_arch_target) {
        printf("B->arch target bytes    %lld\n",
               (long long)((uintptr_t)desc->victim_arch_target - victim_src));
    } else if (desc->victim_arch_target_note) {
        printf("arch target note        %s\n", desc->victim_arch_target_note);
    }
    printf("prime_stub_idx          ");
    for (size_t i = 0; i < prime_n; i++)
        printf("%s%zu", (i == 0) ? "" : ",", prime_stubs[i]);
    printf("\n\n");
    printf("[Probe Geometry]\n");
    print_region_info(&probe_region);
    printf("\n");
    printf("[Results]\n");
    printf("%-28s | %12s | %12s | %12s | %12s\n",
           "case", "ctrl_mean", "atk_mean", "delta(c-a)", "ratio(a/c)");
    printf("-----------------------------+--------------+--------------+--------------+--------------\n");
    printf("%-28s | %12.3Lf | %12.3Lf | %12.3Lf | %12.6Lf\n",
           desc->name,
           res->control.mean,
           res->attack.mean,
           delta,
           ratio);
    printf("\n");
    printf("control p50/p90/p99     : %llu / %llu / %llu\n",
           (unsigned long long)res->control.p50,
           (unsigned long long)res->control.p90,
           (unsigned long long)res->control.p99);
    printf("attack  p50/p90/p99     : %llu / %llu / %llu\n",
           (unsigned long long)res->attack.p50,
           (unsigned long long)res->attack.p90,
           (unsigned long long)res->attack.p99);
    printf("\n");
    printf("[Perf Corroboration]\n");
    printf("%-18s | %12s | %12s | %12s | %12s\n",
           "metric", "ctrl_mean", "atk_mean", "delta(c-a)", "ratio(a/c)");
    printf("-------------------+--------------+--------------+--------------+--------------\n");
    if (perf_res) {
        int shown = 0;

        for (int m = 0; m < PERF_METRIC_COUNT; m++) {
            const long double p_delta = perf_res->control[m].mean - perf_res->attack[m].mean;
            const long double p_ratio = (perf_res->control[m].mean > 0.0L) ?
                (perf_res->attack[m].mean / perf_res->control[m].mean) : 0.0L;

            if (!perf_res->available[m])
                continue;
            printf("%-18s | %12.3Lf | %12.3Lf | %12.3Lf | %12.6Lf\n",
                   perf_metric_name((enum perf_metric_id)m),
                   perf_res->control[m].mean,
                   perf_res->attack[m].mean,
                   p_delta,
                   p_ratio);
            shown = 1;
        }
        if (!shown) {
            printf("%-18s | %12s | %12s | %12s | %12s\n",
                   "unavailable", "-", "-", "-", "-");
        }
    }
    printf("g_sink                  : %llu\n", (unsigned long long)g_sink);
    printf("============================================================\n");
}

static void print_csv(const struct nonbranch_train_if_case *desc,
                      const struct timer_ctx *timer,
                      const char *timer_request,
                      const char *prepare_mode,
                      const size_t *prime_stubs,
                      size_t prime_n,
                      int samples,
                      int perf_samples,
                      int warmup,
                      int train_reps,
                      int scenario_rounds,
                      int perf_scenario_rounds,
                      const struct case_result *res,
                      const struct perf_case_result *perf_res)
{
    const long double delta = res->control.mean - res->attack.mean;
    const long double ratio = (res->control.mean > 0.0L) ?
        (res->attack.mean / res->control.mean) : 0.0L;

    printf("meta,timer_request,%s\n", timer_request);
    printf("meta,timer_backend,%s\n", timer->name);
    printf("meta,icache_prepare,%s\n", prepare_mode);
    printf("meta,perf_note,clear_bit63_from_raw_perf_reads\n");
    printf("meta,samples,%d\n", samples);
    printf("meta,perf_samples,%d\n", perf_samples);
    printf("meta,warmup,%d\n", warmup);
    printf("meta,train_reps,%d\n", train_reps);
    printf("meta,scenario_reps,%d\n", scenario_rounds);
    printf("meta,perf_scenario_reps,%d\n", perf_scenario_rounds);
    printf("meta,probe_body_bytes,%zu\n", desc->probe_bytes);
    printf("meta,train_note,\"%s\"\n", desc->train_note);
    printf("meta,victim_note,\"%s\"\n", desc->victim_note);
    printf("meta,probe_note,\"%s\"\n", desc->probe_note);

    printf("addr,train_source,0x%llx\n",
           (unsigned long long)(uintptr_t)desc->train_source);
    if (desc->victim_entry_addr && desc->victim_entry_addr != desc->victim_source) {
        printf("addr,victim_entry_exec,0x%llx\n",
               (unsigned long long)(uintptr_t)desc->victim_entry_addr);
    }
    printf("addr,victim_source,0x%llx\n",
           (unsigned long long)(uintptr_t)desc->victim_source);
    if (desc->victim_arch_target) {
        printf("addr,victim_arch_target,0x%llx\n",
               (unsigned long long)(uintptr_t)desc->victim_arch_target);
    }
    printf("addr,probe_target,0x%llx\n",
           (unsigned long long)(uintptr_t)desc->probe_target);
    printf("meta,train_victim_low12_match,%s\n",
           ((((uintptr_t)desc->train_source ^ (uintptr_t)desc->victim_source) & 0xfffU) == 0U) ?
           "yes" : "no");
    printf("meta,train_source_line_offset,%llu\n",
           (unsigned long long)((uintptr_t)desc->train_source & 0x3fU));
    printf("meta,victim_source_line_offset,%llu\n",
           (unsigned long long)((uintptr_t)desc->victim_source & 0x3fU));
    printf("meta,victim_to_probe_bytes,%lld\n",
           (long long)((uintptr_t)desc->probe_target - (uintptr_t)desc->victim_source));
    if (desc->victim_arch_target) {
        printf("meta,victim_to_arch_target_bytes,%lld\n",
               (long long)((uintptr_t)desc->victim_arch_target - (uintptr_t)desc->victim_source));
    }
    for (size_t i = 0; i < prime_n; i++)
        printf("prime_stub,%s,%zu\n", desc->name, prime_stubs[i]);

    printf("case,name,control_mean,attack_mean,delta_control_minus_attack,ratio_attack_over_control,control_p50,attack_p50,control_p90,attack_p90\n");
    printf("case,%s,%.6Lf,%.6Lf,%.6Lf,%.6Lf,%llu,%llu,%llu,%llu\n",
           desc->name,
           res->control.mean,
           res->attack.mean,
           delta,
           ratio,
           (unsigned long long)res->control.p50,
           (unsigned long long)res->attack.p50,
           (unsigned long long)res->control.p90,
           (unsigned long long)res->attack.p90);
    printf("perf_case,metric,control_mean,attack_mean,delta_control_minus_attack,ratio_attack_over_control,control_p50,attack_p50,control_p90,attack_p90\n");
    if (perf_res) {
        for (int m = 0; m < PERF_METRIC_COUNT; m++) {
            const long double p_delta = perf_res->control[m].mean - perf_res->attack[m].mean;
            const long double p_ratio = (perf_res->control[m].mean > 0.0L) ?
                (perf_res->attack[m].mean / perf_res->control[m].mean) : 0.0L;

            if (!perf_res->available[m])
                continue;
            printf("perf_case,%s,%.6Lf,%.6Lf,%.6Lf,%.6Lf,%llu,%llu,%llu,%llu\n",
                   perf_metric_name((enum perf_metric_id)m),
                   perf_res->control[m].mean,
                   perf_res->attack[m].mean,
                   p_delta,
                   p_ratio,
                   (unsigned long long)perf_res->control[m].p50,
                   (unsigned long long)perf_res->attack[m].p50,
                   (unsigned long long)perf_res->control[m].p90,
                   (unsigned long long)perf_res->attack[m].p90);
        }
    }
    printf("meta,g_sink,%llu\n", (unsigned long long)g_sink);
}

int nonbranch_train_if_run(const struct nonbranch_train_if_case *desc,
                           int argc,
                           char **argv)
{
    struct timer_ctx timer;
    struct perf_probe_ctx perf;
    struct case_result res;
    struct perf_case_result perf_res;
    size_t prime_stubs[ICACHE_PRIME_STUBS];
    const char *timer_request = "auto";
    enum timer_backend timer_choice = (enum timer_backend)-1;
    int prime_n;
    int cache_fd;
    const char *prepare_mode;
    int csv_mode = 0;
    int argi = 1;
    int samples = 80;
    int perf_samples;
    int warmup = 10;
    int train_reps = 2048;
    int scenario_rounds = 256;
    int perf_scenario_rounds;

    if (!desc || !desc->train_entry || !desc->victim_entry || !desc->probe_entry ||
        !desc->train_source || !desc->victim_source || !desc->probe_target) {
        fprintf(stderr, "invalid case descriptor\n");
        return 1;
    }

    while (argi < argc) {
        if (strcmp(argv[argi], "--csv") == 0) {
            csv_mode = 1;
            argi++;
            continue;
        }
        if (strcmp(argv[argi], "--timer") == 0 && (argi + 1) < argc) {
            int ok = 0;

            timer_request = argv[argi + 1];
            timer_choice = parse_timer_backend(timer_request, &ok);
            if (!ok) {
                fprintf(stderr, "unknown timer backend '%s' (use auto|rdcycle|perf|rdtime|clock)\n",
                        timer_request);
                return 1;
            }
            argi += 2;
            continue;
        }
        break;
    }

    if (argc > argi)
        samples = atoi(argv[argi++]);
    if (argc > argi)
        warmup = atoi(argv[argi++]);
    if (argc > argi)
        train_reps = atoi(argv[argi++]);
    if (argc > argi)
        scenario_rounds = atoi(argv[argi++]);

    if (samples < 20)
        samples = 20;
    if (warmup < 2)
        warmup = 2;
    if (train_reps < 64)
        train_reps = 64;
    if (scenario_rounds < 32)
        scenario_rounds = 32;

    perf_samples = (samples > 12) ? 12 : samples;
    perf_scenario_rounds = (scenario_rounds > 64) ? 64 : scenario_rounds;

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if (timer_init_from_choice(&timer, timer_choice) != 0) {
        fprintf(stderr, "timer init failed for request '%s'\n", timer_request);
        return 1;
    }
    perf_probe_init(&perf);

    prime_n = pick_icache_prime_stubs((unsigned)(((uintptr_t)desc->probe_target >> 6) & 0x1ffU),
                                      prime_stubs, ICACHE_PRIME_STUBS);
    if (prime_n < 3) {
        fprintf(stderr, "not enough congruent stubs for I-cache set priming\n");
        perf_probe_close(&perf);
        timer_close(&timer);
        return 1;
    }

    cache_fd = open_cache_ops();
    prepare_mode = (cache_fd >= 0) ? "iiall" : "set_prime";

    run_warmup(desc, &timer, cache_fd, prime_stubs, (size_t)prime_n,
               warmup, train_reps, scenario_rounds);
    collect_case(desc, &timer, cache_fd, prime_stubs, (size_t)prime_n,
                 samples, train_reps, scenario_rounds, &res);
    collect_perf_case(desc, &perf, cache_fd, prime_stubs, (size_t)prime_n,
                      perf_samples, train_reps, perf_scenario_rounds, &perf_res);

    if (csv_mode)
        print_csv(desc, &timer, timer_request, prepare_mode, prime_stubs, (size_t)prime_n,
                  samples, perf_samples, warmup, train_reps, scenario_rounds,
                  perf_scenario_rounds, &res, &perf_res);
    else
        print_pretty(desc, &timer, timer_request, prepare_mode, prime_stubs, (size_t)prime_n,
                     samples, perf_samples, warmup, train_reps, scenario_rounds,
                     perf_scenario_rounds, &res, &perf_res);

    if (cache_fd >= 0)
        close(cache_fd);
    perf_probe_close(&perf);
    timer_close(&timer);
    return 0;
}

#else

int nonbranch_train_if_run(const struct nonbranch_train_if_case *desc,
                           int argc,
                           char **argv)
{
    (void)desc;
    (void)argc;
    (void)argv;
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
