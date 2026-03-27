#define _GNU_SOURCE

#include "timer_backend.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * Goal:
 *   Implement "method-2": train branch target state, then probe whether
 *   a candidate target becomes faster (possible transient fetch/decode footprint).
 *
 * Why this structure:
 *   - We keep one indirect branch source (`victim_indirect`) and change only the
 *     trained target to isolate predictor effect.
 *   - We add a software I-cache disturbance phase (`soft_evict_icache`) between
 *     training and probe so the probe can observe re-warming tendency.
 *   - We collect control/attack distributions, not single numbers.
 *
 * Main pipeline:
 *   (1) parse arguments
 *   (2) timer setup and sample allocation
 *   (3) warmup rounds to stabilize environment
 *   (4) interleaved control/attack sampling
 *   (5) print table or CSV metrics
 */

typedef uint64_t (*btb_stub_fn)(uint64_t);

extern const uint64_t btb_stub_count;
extern btb_stub_fn btb_stub_table[];

static volatile uint64_t g_sink;

typedef uint64_t (*ind_target_fn)(uint64_t);

struct stats {
    uint64_t min;
    uint64_t p50;
    uint64_t p90;
    uint64_t p99;
    uint64_t max;
    long double mean;
    long double stddev;
};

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
    /* Common summary stats used by both human and CSV outputs. */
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

__attribute__((noinline)) static uint64_t target_probe(uint64_t x)
{
    x += 0x11111111u;
    x ^= 0x9e3779b97f4a7c15ull;
    x += (x << 7);
    return x;
}

__attribute__((noinline)) static uint64_t target_safe(uint64_t x)
{
    x += 0x22222222u;
    x ^= 0x6a09e667f3bcc909ull;
    x += (x << 5);
    return x;
}

/* Keep one indirect branch source site for training/probe. */
__attribute__((noinline)) static uint64_t victim_indirect(ind_target_fn target, uint64_t x)
{
    /* Single branch source for both control and attack paths. */
    return target(x);
}

/*
 * Soft I-cache disturbance via dense 64B-aligned BTB stubs.
 * This is not a perfect flush; it is a portable pressure phase for user space.
 */
static void soft_evict_icache(void)
{
    uint64_t x = 1;
    const size_t n = (size_t)btb_stub_count;

    for (int pass = 0; pass < 2; pass++) {
        for (size_t i = 0; i < n; i++) {
            const size_t idx = (i * 131u + 17u) % n;
            x = btb_stub_table[idx](x);
        }
    }

    g_sink ^= x;
}

static uint64_t measure_probe_once(const struct timer_ctx *timer)
{
    /* Probe primitive: measure target_probe latency after scenario setup. */
    uint64_t x = 1;
    const uint64_t t0 = timer_read(timer);
    x = target_probe(x);
    const uint64_t t1 = timer_read(timer);
    g_sink += x;
    return t1 - t0;
}

/*
 * Method-2 control:
 *   train victim->safe, evict icache, run victim->safe, then probe target_probe latency.
 */
static uint64_t run_control_once(const struct timer_ctx *timer, int train_reps, int scenario_rounds)
{
    /* Control path: train and execute safe target only. */
    uint64_t total = 0;

    for (int r = 0; r < scenario_rounds; r++) {
        uint64_t x = 1;

        for (int i = 0; i < train_reps; i++)
            x = victim_indirect(target_safe, x);

        soft_evict_icache();
        x = victim_indirect(target_safe, x);
        g_sink ^= x;
        total += measure_probe_once(timer);
    }

    return total;
}

/*
 * Method-2 attack:
 *   train victim->probe, evict icache, run victim->safe once,
 *   if predictor still points to probe target, transient fetch/decode may warm probe path.
 */
static uint64_t run_attack_once(const struct timer_ctx *timer, int train_reps, int scenario_rounds)
{
    /* Attack path: train probe target, then redirect once to safe target before probing. */
    uint64_t total = 0;

    for (int r = 0; r < scenario_rounds; r++) {
        uint64_t x = 1;

        for (int i = 0; i < train_reps; i++)
            x = victim_indirect(target_probe, x);

        soft_evict_icache();
        x = victim_indirect(target_safe, x);
        g_sink ^= x;
        total += measure_probe_once(timer);
    }

    return total;
}

static void print_pretty(const struct timer_ctx *timer,
                         int samples,
                         int warmup,
                         int train_reps,
                         int scenario_rounds,
                         const struct stats *ctrl,
                         const struct stats *atk)
{
    /* Readable report for manual inspection during experiment iteration. */
    const long double delta = ctrl->mean - atk->mean;
    const long double ratio = (ctrl->mean > 0.0L) ? (atk->mean / ctrl->mean) : 0.0L;

    printf("============================================================\n");
    printf("  Method-2 Train->Probe Transient Access Check\n");
    printf("============================================================\n");
    printf("timer backend : %s\n", timer->name);
    printf("samples       : %d\n", samples);
    printf("warmup        : %d\n", warmup);
    printf("train reps    : %d\n", train_reps);
    printf("scenario reps : %d\n", scenario_rounds);
    printf("\n");
    printf("%-20s | %12s | %12s | %12s | %12s\n",
           "mode", "mean_ticks", "p50", "p90", "p99");
    printf("---------------------+--------------+--------------+--------------+--------------\n");
    printf("%-20s | %12.3Lf | %12llu | %12llu | %12llu\n",
           "control(no-train)",
           ctrl->mean,
           (unsigned long long)ctrl->p50,
           (unsigned long long)ctrl->p90,
           (unsigned long long)ctrl->p99);
    printf("%-20s | %12.3Lf | %12llu | %12llu | %12llu\n",
           "attack(train-probe)",
           atk->mean,
           (unsigned long long)atk->p50,
           (unsigned long long)atk->p90,
           (unsigned long long)atk->p99);
    printf("\n");
    printf("delta(control-attack): %.3Lf ticks\n", delta);
    printf("ratio(attack/control): %.6Lf\n", ratio);
    printf("g_sink               : %llu\n", (unsigned long long)g_sink);
    printf("============================================================\n");
}

static void print_csv(const struct timer_ctx *timer,
                      int samples,
                      int warmup,
                      int train_reps,
                      int scenario_rounds,
                      const struct stats *ctrl,
                      const struct stats *atk)
{
    /* Structured output for scripts and cross-run comparison. */
    const long double delta = ctrl->mean - atk->mean;
    const long double ratio = (ctrl->mean > 0.0L) ? (atk->mean / ctrl->mean) : 0.0L;

    printf("meta,timer_backend,%s\n", timer->name);
    printf("meta,samples,%d\n", samples);
    printf("meta,warmup,%d\n", warmup);
    printf("meta,train_reps,%d\n", train_reps);
    printf("meta,scenario_rounds,%d\n", scenario_rounds);
    printf("case,mean_ticks,p50,p90,p99,min,max,stddev\n");
    printf("control,%.3Lf,%llu,%llu,%llu,%llu,%llu,%.3Lf\n",
           ctrl->mean,
           (unsigned long long)ctrl->p50,
           (unsigned long long)ctrl->p90,
           (unsigned long long)ctrl->p99,
           (unsigned long long)ctrl->min,
           (unsigned long long)ctrl->max,
           ctrl->stddev);
    printf("attack,%.3Lf,%llu,%llu,%llu,%llu,%llu,%.3Lf\n",
           atk->mean,
           (unsigned long long)atk->p50,
           (unsigned long long)atk->p90,
           (unsigned long long)atk->p99,
           (unsigned long long)atk->min,
           (unsigned long long)atk->max,
           atk->stddev);
    printf("metric,delta_control_minus_attack,%.6Lf\n", delta);
    printf("metric,ratio_attack_over_control,%.6Lf\n", ratio);
    printf("meta,g_sink,%llu\n", (unsigned long long)g_sink);
}

int main(int argc, char **argv)
{
    /*
     * Ordered flow:
     *   A) parse mode and numeric knobs
     *   B) init timer + buffers
     *   C) warmup to reduce cold-state bias
     *   D) collect paired control/attack samples
     *   E) emit pretty or CSV output
     */
    struct timer_ctx timer;
    int samples = 200;
    int warmup = 40;
    int train_reps = 2048;
    int scenario_rounds = 256;
    int out_csv = 0;
    int argi = 1;

    uint64_t *ctrl_arr;
    uint64_t *atk_arr;
    struct stats ctrl_st;
    struct stats atk_st;

    if (argc > 1 && strcmp(argv[1], "--csv") == 0) {
        out_csv = 1;
        argi = 2;
    }

    if (argi < argc)
        samples = atoi(argv[argi++]);
    if (argi < argc)
        warmup = atoi(argv[argi++]);
    if (argi < argc)
        train_reps = atoi(argv[argi++]);
    if (argi < argc)
        scenario_rounds = atoi(argv[argi++]);

    if (samples < 20)
        samples = 20;
    if (warmup < 5)
        warmup = 5;
    if (train_reps < 64)
        train_reps = 64;
    if (scenario_rounds < 8)
        scenario_rounds = 8;

    if ((size_t)btb_stub_count < 256) {
        fprintf(stderr, "need >=256 BTB stubs for eviction, got %llu\n",
                (unsigned long long)btb_stub_count);
        return 1;
    }

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }

    ctrl_arr = (uint64_t *)calloc((size_t)samples, sizeof(*ctrl_arr));
    atk_arr = (uint64_t *)calloc((size_t)samples, sizeof(*atk_arr));
    if (!ctrl_arr || !atk_arr) {
        fprintf(stderr, "calloc failed\n");
        free(ctrl_arr);
        free(atk_arr);
        timer_close(&timer);
        return 1;
    }

    for (int i = 0; i < warmup; i++) {
        (void)run_control_once(&timer, train_reps, scenario_rounds);
        (void)run_attack_once(&timer, train_reps, scenario_rounds);
    }

    for (int i = 0; i < samples; i++) {
        ctrl_arr[i] = run_control_once(&timer, train_reps, scenario_rounds);
        atk_arr[i] = run_attack_once(&timer, train_reps, scenario_rounds);
    }

    ctrl_st = calc_stats(ctrl_arr, samples);
    atk_st = calc_stats(atk_arr, samples);

    if (out_csv)
        print_csv(&timer, samples, warmup, train_reps, scenario_rounds, &ctrl_st, &atk_st);
    else
        print_pretty(&timer, samples, warmup, train_reps, scenario_rounds, &ctrl_st, &atk_st);

    free(ctrl_arr);
    free(atk_arr);
    timer_close(&timer);
    return 0;
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
