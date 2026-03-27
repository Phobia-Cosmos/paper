#define _GNU_SOURCE

#include "cache_ops_abi.h"
#include "timer_backend.h"
#include "train_victim_ex_runtime.h"

#include <fcntl.h>
#include <math.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <unistd.h>

#ifdef __riscv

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
    uint64_t control_hits;
    uint64_t attack_hits;
    long double control_hit_rate;
    long double attack_hit_rate;
};

struct region_geom {
    const char *name;
    uintptr_t start;
    uintptr_t end;
    size_t bytes;
    unsigned first_set;
    unsigned last_set;
    unsigned pkt_idx;
    unsigned offset;
    unsigned line_count;
};

#define CALIB_ROUNDS 128

static int cmp_u64(const void *a, const void *b)
{
    const uint64_t va = *(const uint64_t *)a;
    const uint64_t vb = *(const uint64_t *)b;
    return (va > vb) - (va < vb);
}

static struct stats calc_stats(uint64_t *arr, int n)
{
    struct stats st;
    long double sum = 0.0L;
    long double var = 0.0L;

    memset(&st, 0, sizeof(st));
    st.min = UINT64_MAX;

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
    st.stddev = sqrtl(var / (long double)n);
    qsort(arr, (size_t)n, sizeof(arr[0]), cmp_u64);
    st.p50 = arr[n / 2];
    st.p90 = arr[(n * 90) / 100];
    st.p99 = arr[(n * 99) / 100];
    return st;
}

static __attribute__((always_inline)) inline uint64_t rdcycle_fast(void)
{
    uint64_t v;
    asm volatile("rdcycle %0" : "=r"(v));
    return v;
}

static inline void full_mb(void)
{
    asm volatile("fence rw,rw" ::: "memory");
}

static inline void dcache_civa_u(void *addr)
{
    asm volatile(
        "xor a7, a7, a7\n"
        "add a7, a7, %0\n"
        ".long 0x278800b\n"
        :
        : "r"(addr)
        : "a7", "memory");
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
    const int fd = open("/dev/cache_ops", O_RDWR);
    return (fd >= 0) ? fd : -1;
}

static struct region_geom describe_region(const char *name, uintptr_t start, size_t bytes)
{
    struct region_geom g;
    const uintptr_t line_base = start & ~(uintptr_t)0x3fU;
    const uintptr_t end = start + bytes;
    const uintptr_t last_addr = end ? (end - 1) : start;

    memset(&g, 0, sizeof(g));
    g.name = name;
    g.start = start;
    g.end = end;
    g.bytes = bytes;
    g.offset = (unsigned)(start & 0x3fU);
    g.pkt_idx = (unsigned)((start >> 4) & 0x3U);
    g.first_set = (unsigned)((start >> 6) & 0x1ffU);
    g.last_set = (unsigned)((last_addr >> 6) & 0x1ffU);
    g.line_count = (unsigned)(((end - line_base) + 63U) / 64U);
    return g;
}

static void print_addr_info(const char *name, const void *p)
{
    const uintptr_t a = (uintptr_t)p;
    printf("%-24s 0x%016llx  set=%3u pkt=%u off=%2u\n",
           name,
           (unsigned long long)a,
           (unsigned)((a >> 6) & 0x1ffU),
           (unsigned)((a >> 4) & 0x3U),
           (unsigned)(a & 0x3fU));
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

static int flush_probe_line(int cache_fd, void *addr)
{
    const unsigned long va = (unsigned long)(uintptr_t)addr;

    full_mb();
    if (cache_fd >= 0) {
        if (ioctl(cache_fd, CACHE_OP_DCACHE_CIVA, va) == 0) {
            full_mb();
            return 0;
        }
        if (ioctl(cache_fd, CACHE_OP_DCACHE_CIALL, 0) == 0) {
            full_mb();
            return 0;
        }
    }
    dcache_civa_u(addr);
    full_mb();
    return 0;
}

static uint64_t timed_reload_line(const volatile uint8_t *p)
{
    uint64_t t0, t1;
    volatile uint8_t v;

    full_mb();
    t0 = rdcycle_fast();
    v = *p;
    full_mb();
    t1 = rdcycle_fast();
    asm volatile("" : : "r"(v) : "memory");
    return t1 - t0;
}

static void warm_probe_code(const struct train_victim_ex_case *desc,
                            volatile uint8_t *dummy_line)
{
    uint64_t x = 1;
    volatile uint8_t **slot;

    if (!desc || !desc->probe_entry || !desc->probe_line_slot)
        return;
    slot = desc->probe_line_slot;
    *slot = dummy_line;
    for (int i = 0; i < 2; i++)
        x = desc->probe_entry(x);
    *slot = dummy_line;
    g_sink ^= x;
}

static uint64_t calibrate_reload_threshold(int cache_fd,
                                           volatile uint8_t **slot,
                                           volatile uint8_t *real_line,
                                           volatile uint8_t *dummy_line,
                                           const struct train_victim_ex_case *desc)
{
    uint64_t hot[CALIB_ROUNDS];
    uint64_t cold[CALIB_ROUNDS];

    for (int i = 0; i < CALIB_ROUNDS; i++) {
        warm_probe_code(desc, dummy_line);
        *slot = real_line;
        hot[i] = timed_reload_line(real_line);

        (void)flush_probe_line(cache_fd, (void *)(uintptr_t)real_line);
        cold[i] = timed_reload_line(real_line);
    }

    qsort(hot, CALIB_ROUNDS, sizeof(hot[0]), cmp_u64);
    qsort(cold, CALIB_ROUNDS, sizeof(cold[0]), cmp_u64);
    return (hot[(CALIB_ROUNDS * 90) / 100] + cold[(CALIB_ROUNDS * 10) / 100]) / 2;
}

static uint64_t run_once(const struct train_victim_ex_case *desc,
                         int cache_fd,
                         int do_training,
                         int train_reps,
                         int scenario_rounds,
                         volatile uint8_t **slot,
                         volatile uint8_t *real_line,
                         volatile uint8_t *dummy_line,
                         uint64_t threshold,
                         uint64_t *hit_count)
{
    uint64_t total = 0;
    uint64_t hits = 0;

    for (int r = 0; r < scenario_rounds; r++) {
        uint64_t x = 1;
        uint64_t dt;

        warm_probe_code(desc, dummy_line);

        if (do_training) {
            for (int i = 0; i < train_reps; i++)
                x = desc->train_entry(x);
        }

        *slot = real_line;
        (void)flush_probe_line(cache_fd, (void *)(uintptr_t)real_line);
        x = desc->victim_entry(x);
        full_mb();
        g_sink ^= x;

        dt = timed_reload_line(real_line);
        total += dt;
        if (threshold && dt < threshold)
            hits++;
    }

    if (hit_count)
        *hit_count = hits;
    return total;
}

static void run_warmup(const struct train_victim_ex_case *desc,
                       int cache_fd,
                       int warmup,
                       int train_reps,
                       int scenario_rounds,
                       volatile uint8_t **slot,
                       volatile uint8_t *real_line,
                       volatile uint8_t *dummy_line,
                       uint64_t threshold)
{
    for (int i = 0; i < warmup; i++) {
        (void)run_once(desc, cache_fd, 0, train_reps, scenario_rounds,
                       slot, real_line, dummy_line, threshold, NULL);
        (void)run_once(desc, cache_fd, 1, train_reps, scenario_rounds,
                       slot, real_line, dummy_line, threshold, NULL);
    }
}

static void collect_case(const struct train_victim_ex_case *desc,
                         int cache_fd,
                         int samples,
                         int train_reps,
                         int scenario_rounds,
                         volatile uint8_t **slot,
                         volatile uint8_t *real_line,
                         volatile uint8_t *dummy_line,
                         uint64_t threshold,
                         struct case_result *out)
{
    uint64_t *ctrl_arr = (uint64_t *)calloc((size_t)samples, sizeof(*ctrl_arr));
    uint64_t *atk_arr = (uint64_t *)calloc((size_t)samples, sizeof(*atk_arr));

    memset(out, 0, sizeof(*out));
    if (!ctrl_arr || !atk_arr) {
        fprintf(stderr, "calloc failed\n");
        free(ctrl_arr);
        free(atk_arr);
        exit(1);
    }

    for (int i = 0; i < samples; i++) {
        uint64_t ctrl_hits = 0;
        uint64_t atk_hits = 0;

        if ((i & 1) == 0) {
            ctrl_arr[i] = run_once(desc, cache_fd, 0, train_reps, scenario_rounds,
                                   slot, real_line, dummy_line, threshold, &ctrl_hits);
            atk_arr[i] = run_once(desc, cache_fd, 1, train_reps, scenario_rounds,
                                  slot, real_line, dummy_line, threshold, &atk_hits);
        } else {
            atk_arr[i] = run_once(desc, cache_fd, 1, train_reps, scenario_rounds,
                                  slot, real_line, dummy_line, threshold, &atk_hits);
            ctrl_arr[i] = run_once(desc, cache_fd, 0, train_reps, scenario_rounds,
                                   slot, real_line, dummy_line, threshold, &ctrl_hits);
        }

        out->control_hits += ctrl_hits;
        out->attack_hits += atk_hits;
    }

    out->control = calc_stats(ctrl_arr, samples);
    out->attack = calc_stats(atk_arr, samples);
    out->control_hit_rate = (long double)out->control_hits /
                            ((long double)samples * (long double)scenario_rounds);
    out->attack_hit_rate = (long double)out->attack_hits /
                           ((long double)samples * (long double)scenario_rounds);

    free(ctrl_arr);
    free(atk_arr);
}

static void print_pretty(const struct train_victim_ex_case *desc,
                         const char *timer_request,
                         const char *timer_backend_name,
                         const char *prepare_mode,
                         volatile uint8_t *real_line,
                         int samples,
                         int warmup,
                         int train_reps,
                         int scenario_rounds,
                         uint64_t threshold,
                         const struct case_result *res)
{
    const long double delta = res->control.mean - res->attack.mean;
    const long double ratio = (res->control.mean > 0.0L) ?
        (res->attack.mean / res->control.mean) : 0.0L;
    const uintptr_t train_src = (uintptr_t)desc->train_source;
    const uintptr_t victim_src = (uintptr_t)desc->victim_source;
    const uintptr_t probe = (uintptr_t)desc->probe_target;
    const struct region_geom probe_region =
        describe_region("probe code region", probe, desc->probe_code_bytes + 4U);

    printf("============================================================\n");
    printf("  %s [EX-FR]\n", desc->title);
    printf("============================================================\n");
    printf("timer request : %s\n", timer_request);
    printf("timer backend : %s\n", timer_backend_name);
    printf("dcache prep   : %s\n", prepare_mode);
    printf("samples       : %d\n", samples);
    printf("warmup        : %d\n", warmup);
    printf("train reps    : %d\n", train_reps);
    printf("scenario reps : %d\n", scenario_rounds);
    printf("reload thres  : %llu cycles\n", (unsigned long long)threshold);
    printf("probe code    : %zu bytes\n", desc->probe_code_bytes);
    printf("\n[Case Notes]\n");
    printf("train         : %s\n", desc->train_note);
    printf("victim        : %s\n", desc->victim_note);
    printf("probe         : %s\n", desc->probe_note);
    printf("signal        : reload time of shared D-cache line T after victim B\n");
    printf("\n[Address Layout]\n");
    print_addr_info("train_source(A)", desc->train_source);
    if (desc->victim_entry_addr && desc->victim_entry_addr != desc->victim_source)
        print_addr_info("victim_entry(exec)", desc->victim_entry_addr);
    print_addr_info("victim_source(B)", desc->victim_source);
    if (desc->victim_arch_target)
        print_addr_info("victim_arch_target", desc->victim_arch_target);
    print_addr_info("probe_target(C)", desc->probe_target);
    print_addr_info("probe_line(T)", (const void *)real_line);
    printf("A/B low12 match         %s\n",
           (((train_src ^ victim_src) & 0xfffU) == 0U) ? "yes" : "no");
    printf("A source line offset    %llu\n",
           (unsigned long long)(train_src & 0x3fU));
    printf("B source line offset    %llu\n",
           (unsigned long long)(victim_src & 0x3fU));
    printf("B->C bytes              %lld\n",
           (long long)(probe - victim_src));
    if (desc->victim_arch_target) {
        printf("B->arch target bytes    %lld\n",
               (long long)((uintptr_t)desc->victim_arch_target - victim_src));
    } else if (desc->victim_arch_target_note) {
        printf("arch target note        %s\n", desc->victim_arch_target_note);
    }
    printf("T D-cache set           %u\n",
           (unsigned)(((uintptr_t)real_line >> 6) & 0x1ffU));
    printf("\n[Probe Geometry]\n");
    print_region_info(&probe_region);
    printf("\n[Results]\n");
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
    printf("control hit rate        : %.4Lf\n", res->control_hit_rate);
    printf("attack  hit rate        : %.4Lf\n", res->attack_hit_rate);
    printf("hit-rate delta(c-a)     : %.4Lf\n", res->control_hit_rate - res->attack_hit_rate);
    printf("g_sink                  : %llu\n", (unsigned long long)g_sink);
    printf("============================================================\n");
}

static void print_csv(const struct train_victim_ex_case *desc,
                      const char *timer_request,
                      const char *timer_backend_name,
                      const char *prepare_mode,
                      volatile uint8_t *real_line,
                      int samples,
                      int warmup,
                      int train_reps,
                      int scenario_rounds,
                      uint64_t threshold,
                      const struct case_result *res)
{
    const long double delta = res->control.mean - res->attack.mean;
    const long double ratio = (res->control.mean > 0.0L) ?
        (res->attack.mean / res->control.mean) : 0.0L;

    printf("meta,timer_request,%s\n", timer_request);
    printf("meta,timer_backend,%s\n", timer_backend_name);
    printf("meta,dcache_prepare,%s\n", prepare_mode);
    printf("meta,samples,%d\n", samples);
    printf("meta,warmup,%d\n", warmup);
    printf("meta,train_reps,%d\n", train_reps);
    printf("meta,scenario_reps,%d\n", scenario_rounds);
    printf("meta,reload_threshold,%llu\n", (unsigned long long)threshold);
    printf("meta,probe_code_bytes,%zu\n", desc->probe_code_bytes);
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
    printf("addr,probe_line,0x%llx\n",
           (unsigned long long)(uintptr_t)real_line);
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
    printf("meta,control_hit_rate,%.6Lf\n", res->control_hit_rate);
    printf("meta,attack_hit_rate,%.6Lf\n", res->attack_hit_rate);
    printf("meta,g_sink,%llu\n", (unsigned long long)g_sink);
}

int train_victim_ex_run(const struct train_victim_ex_case *desc,
                        int argc,
                        char **argv)
{
    struct timer_ctx timer;
    struct case_result res;
    const char *timer_request = "rdcycle";
    int csv_mode = 0;
    int argi = 1;
    int samples = 80;
    int warmup = 10;
    int train_reps = 2048;
    int scenario_rounds = 256;
    int cache_fd;
    uint8_t *probe_buf = NULL;
    volatile uint8_t *real_line;
    volatile uint8_t *dummy_line;
    uint64_t threshold;

    if (!desc || !desc->train_entry || !desc->victim_entry || !desc->probe_entry ||
        !desc->train_source || !desc->victim_source || !desc->probe_target ||
        !desc->probe_line_slot) {
        fprintf(stderr, "invalid ex case descriptor\n");
        return 1;
    }

    while (argi < argc) {
        if (strcmp(argv[argi], "--csv") == 0) {
            csv_mode = 1;
            argi++;
            continue;
        }
        if (strcmp(argv[argi], "--timer") == 0 && (argi + 1) < argc) {
            timer_request = argv[argi + 1];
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

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if (strcmp(timer_request, "rdcycle") != 0 && strcmp(timer_request, "auto") != 0) {
        fprintf(stderr, "EX runtime currently supports only --timer rdcycle|auto\n");
        return 1;
    }
    if (timer_init_preferred(&timer, TIMER_RDCYCLE) != 0) {
        fprintf(stderr, "rdcycle timer init failed\n");
        return 1;
    }

    if (posix_memalign((void **)&probe_buf, 64, 256) != 0 || !probe_buf) {
        fprintf(stderr, "posix_memalign failed\n");
        timer_close(&timer);
        return 1;
    }
    memset(probe_buf, 0x5a, 256);
    real_line = probe_buf;
    dummy_line = probe_buf + 128;
    *desc->probe_line_slot = real_line;

    cache_fd = open_cache_ops();
    threshold = calibrate_reload_threshold(cache_fd, desc->probe_line_slot,
                                           real_line, dummy_line, desc);

    run_warmup(desc, cache_fd, warmup, train_reps, scenario_rounds,
               desc->probe_line_slot, real_line, dummy_line, threshold);
    collect_case(desc, cache_fd, samples, train_reps, scenario_rounds,
                 desc->probe_line_slot, real_line, dummy_line, threshold, &res);

    if (csv_mode) {
        print_csv(desc, timer_request, timer.name, "dcache_civa", real_line,
                  samples, warmup, train_reps, scenario_rounds, threshold, &res);
    } else {
        print_pretty(desc, timer_request, timer.name, "dcache_civa", real_line,
                     samples, warmup, train_reps, scenario_rounds, threshold, &res);
    }

    if (cache_fd >= 0)
        close(cache_fd);
    free(probe_buf);
    timer_close(&timer);
    return 0;
}

#else

int train_victim_ex_run(const struct train_victim_ex_case *desc,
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
