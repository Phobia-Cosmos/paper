#include "timer_backend.h"

#include <inttypes.h>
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
 *   Coarsely recover BTB index periodicity / alias candidates from user space.
 *
 * Method:
 *   Keep one victim branch stub fixed. For each attacker stub:
 *     - baseline: train victim -> probe victim
 *     - attack  : train attacker -> probe victim
 *   Large attack-baseline deltas indicate potential BTB set/index conflict.
 *
 * Main pipeline:
 *   (1) load stub table and choose victim
 *   (2) scan all attacker indices
 *   (3) rank top deltas
 *   (4) estimate periodicity in stub units
 */

typedef uint64_t (*btb_stub_fn)(uint64_t);

/*
 * 实验核心：固定 victim 分支桩，遍历 attacker 分支桩做“训练→探测”，
 * 用 victim 探测时延变化（attack-base）识别可能共享 BTB 索引/集合的地址。
 */
extern const uint64_t btb_stub_count;
extern btb_stub_fn btb_stub_table[];

/* 每个 attacker 样本的原始/对照统计。 */
struct sample {
    size_t idx;
    double base;
    double attack;
    double delta;
};

static volatile uint64_t g_sink;

/* 调用第 idx 个分支桩，x 作为数据依赖输入避免被优化。 */
static inline uint64_t call_stub_once(size_t idx, uint64_t x)
{
    /* One branch source invocation; x keeps data dependency alive. */
    return btb_stub_table[idx](x);
}

static void run_stub_reps(size_t idx, int reps)
{
    /* Repetition amplifies predictor state impact before probing. */
    uint64_t x = 1;
    for (int i = 0; i < reps; i++)
        x = call_stub_once(idx, x);
    g_sink += x;
}

/*
 * train_idx: 先高频执行的“训练分支源”；
 * probe_idx: 被测的 victim 分支源。
 * 这里的 probe 指“测 victim 延迟”，不是必须使用 Prime+Probe 内存缓存范式。
 */
static double measure_probe(const struct timer_ctx *t, size_t train_idx, size_t probe_idx,
                            int train_reps, int probe_reps, int samples)
{
    /* Core primitive: train one source, then time victim probe source. */
    uint64_t total_ticks = 0;

    for (int s = 0; s < samples; s++) {
        uint64_t t0;
        uint64_t t1;

        run_stub_reps(train_idx, train_reps);
        t0 = timer_read(t);
        run_stub_reps(probe_idx, probe_reps);
        t1 = timer_read(t);
        total_ticks += (t1 - t0);
    }

    return (double)total_ticks / (double)samples / (double)probe_reps;
}

static int cmp_delta_desc(const void *a, const void *b)
{
    const struct sample *sa = (const struct sample *)a;
    const struct sample *sb = (const struct sample *)b;
    if (sa->delta < sb->delta)
        return 1;
    if (sa->delta > sb->delta)
        return -1;
    return 0;
}

static size_t estimate_period(const struct sample *arr, size_t n)
{
    /* Heuristic period scan for repeated hot-delta spacing. */
    double mean = 0.0;
    double var = 0.0;
    size_t best_p = 0;
    double best_score = -1.0;

    for (size_t i = 0; i < n; i++)
        mean += arr[i].delta;
    mean /= (double)n;

    for (size_t i = 0; i < n; i++) {
        double d = arr[i].delta - mean;
        var += d * d;
    }
    var /= (double)n;

    {
        double stdv = sqrt(var);
        double th = mean + 2.0 * stdv;

        for (size_t p = 1; p <= (n / 2); p++) {
            double score = 0.0;
            for (size_t i = 0; i + p < n; i++) {
                if (arr[i].delta > th && arr[i + p].delta > th)
                    score += 1.0;
            }
            if (score > best_score) {
                best_score = score;
                best_p = p;
            }
        }
    }

    return best_p;
}

int main(int argc, char **argv)
{
    /*
     * Ordered flow:
     *   A) parse scan parameters
     *   B) initialize timer and sample buffers
     *   C) run baseline/attack scan over all attacker indices
     *   D) print top aliases and estimated period
     */
    struct timer_ctx timer;
    size_t n;
    size_t victim;
    int train_reps = 512;
    int probe_reps = 64;
    int samples = 60;
    struct sample *data;
    struct sample *top;

    if (argc > 1)
        train_reps = atoi(argv[1]);
    if (argc > 2)
        probe_reps = atoi(argv[2]);
    if (argc > 3)
        samples = atoi(argv[3]);

    /*
     * btb_stub 是一组地址规则排布的小分支函数（通常等间隔放置），用于扫描索引规律。
     * victim 取 n/3 仅为避开边界与过近邻居，减少端点效应；可改成任意中间位置复验。
     * btb_stub_table 存放每个桩函数入口地址。
     */
    n = (size_t)btb_stub_count;
    if (n < 64) {
        fprintf(stderr, "stub count too small: %zu\n", n);
        return 1;
    }

    victim = n / 3;

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }

    data = (struct sample *)calloc(n, sizeof(*data));
    top = (struct sample *)calloc(n, sizeof(*top));
    if (!data || !top) {
        fprintf(stderr, "oom\n");
        timer_close(&timer);
        free(data);
        free(top);
        return 1;
    }

    printf("timer backend: %s\n", timer.name);
    printf("btb stubs=%zu victim=%zu victim_addr=0x%llx\n",
           n, victim, (unsigned long long)(uintptr_t)btb_stub_table[victim]);
    printf("train_reps=%d probe_reps=%d samples=%d\n",
           train_reps, probe_reps, samples);
    printf("idx,attacker_addr,base_ticks,attack_ticks,delta_ticks\n");

    /*
     * 对每个 attacker：
     * - base: victim 训练 + victim 探测（自基线）
     * - attack: attacker 训练 + victim 探测
     * delta=attack-base 越大，越可能发生 BTB 竞争/别名。
     */
    for (size_t i = 0; i < n; i++) {
        double base;
        double attack;

        if (i == victim)
            continue;

        base = measure_probe(&timer, victim, victim, train_reps, probe_reps, samples);
        attack = measure_probe(&timer, i, victim, train_reps, probe_reps, samples);

        data[i].idx = i;
        data[i].base = base;
        data[i].attack = attack;
        data[i].delta = attack - base;

        printf("%zu,0x%llx,%.4f,%.4f,%.4f\n",
               i,
               (unsigned long long)(uintptr_t)btb_stub_table[i],
               base,
               attack,
               data[i].delta);
    }

    memcpy(top, data, n * sizeof(*top));
    qsort(top, n, sizeof(*top), cmp_delta_desc);

    printf("\nTop alias candidates (largest delta):\n");
    printf("rank,idx,addr,delta,idx_delta\n");
    for (size_t k = 0; k < 16 && k < n; k++) {
        if (top[k].idx == 0 && top[k].delta == 0.0)
            continue;
        printf("%zu,%zu,0x%llx,%.4f,%lld\n",
               k,
               top[k].idx,
               (unsigned long long)(uintptr_t)btb_stub_table[top[k].idx],
               top[k].delta,
               (long long)top[k].idx - (long long)victim);
    }

    {
        size_t period = estimate_period(data, n);
        if (period > 0)
            printf("\nEstimated index period in stub units: %zu\n", period);
        else
            printf("\nEstimated index period in stub units: n/a\n");

        if (period > 0)
            printf("Estimated PC stride period bytes: %zu\n", period * (size_t)64);
    }

    free(data);
    free(top);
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
