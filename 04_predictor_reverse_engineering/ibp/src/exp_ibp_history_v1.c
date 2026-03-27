#include "timer_backend.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * Goal:
 *   Probe how indirect predictor behavior depends on path/history and source/target.
 *
 * Method:
 *   We support two scan dimensions:
 *     - target_scan: vary training target, fixed source
 *     - site_scan  : vary training source, fixed target
 *   plus history modes (fixed/alternating/lfsr-random) to stress history coupling.
 *
 * Main pipeline:
 *   (1) choose victim site/target
 *   (2) configure history pattern
 *   (3) scan selected dimension and print attack-baseline deltas
 */

typedef uint64_t (*ibp_target_fn)(uint64_t);
typedef uint64_t (*ibp_site_fn)(ibp_target_fn, uint64_t);

extern const uint64_t ibp_target_count;
extern const uint64_t ibp_site_count;
extern ibp_target_fn ibp_target_table[];
extern ibp_site_fn ibp_site_table[];

static volatile uint64_t g_sink;

static uint32_t lfsr_next(uint32_t x)
{
    /* Lightweight pseudo-random generator for branch-history perturbation. */
    uint32_t bit = ((x >> 0) ^ (x >> 2) ^ (x >> 3) ^ (x >> 5)) & 1u;
    return (x >> 1) | (bit << 31);
}

static void run_history_pattern(int mode, int reps)
{
    /* Build controllable direction history before indirect-branch training. */
    uint64_t x = 0x12345678u;
    uint32_t lfsr = 0xace1u;

    for (int i = 0; i < reps; i++) {
        int cond;

        if (mode == 0)
            cond = 1;
        else if (mode == 1)
            cond = (i & 1);
        else {
            lfsr = lfsr_next(lfsr);
            cond = (int)(lfsr & 1u);
        }

        if (cond)
            x += (uint64_t)(i + 1);
        else
            x ^= (uint64_t)(i * 3 + 7);
    }

    g_sink ^= x;
}

static void run_indirect(size_t site_idx, size_t target_idx, int reps)
{
    /* Repeatedly execute selected indirect source->target pair. */
    uint64_t x = 1;
    ibp_site_fn site = ibp_site_table[site_idx];
    ibp_target_fn target = ibp_target_table[target_idx];

    for (int i = 0; i < reps; i++)
        x = site(target, x);

    g_sink += x;
}

static double measure_probe(const struct timer_ctx *t,
                            size_t train_site,
                            size_t probe_site,
                            size_t train_target,
                            size_t probe_target,
                            int history_mode,
                            int history_reps,
                            int train_reps,
                            int probe_reps,
                            int samples)
{
    /* Unified measurement primitive for both target and source scans. */
    uint64_t total = 0;

    for (int s = 0; s < samples; s++) {
        uint64_t t0;
        uint64_t t1;

        run_history_pattern(history_mode, history_reps);
        run_indirect(train_site, train_target, train_reps);

        t0 = timer_read(t);
        run_indirect(probe_site, probe_target, probe_reps);
        t1 = timer_read(t);

        total += (t1 - t0);
    }

    return (double)total / (double)samples / (double)probe_reps;
}

int main(int argc, char **argv)
{
    /*
     * Ordered flow:
     *   A) parse scan/history knobs and victim selectors
     *   B) print fixed victim context
     *   C) run target_scan or site_scan
     *   D) emit delta table for offline conflict analysis
     */
    struct timer_ctx timer;
    size_t nt = (size_t)ibp_target_count;
    size_t ns = (size_t)ibp_site_count;
    int scan_dim = 0;
    int history_mode = 0;
    int train_reps = 1024;
    int probe_reps = 64;
    int samples = 100;
    int history_reps = 256;
    size_t victim_site;
    size_t victim_target;

    if (nt < 8 || ns < 8) {
        fprintf(stderr, "ibp tables too small: targets=%zu sites=%zu\n", nt, ns);
        return 1;
    }

    victim_site = ns / 3;
    victim_target = nt / 3;

    if (argc > 1)
        scan_dim = atoi(argv[1]);
    if (argc > 2)
        history_mode = atoi(argv[2]);
    if (argc > 3)
        train_reps = atoi(argv[3]);
    if (argc > 4)
        probe_reps = atoi(argv[4]);
    if (argc > 5)
        samples = atoi(argv[5]);
    if (argc > 6)
        history_reps = atoi(argv[6]);
    if (argc > 7)
        victim_site = (size_t)strtoull(argv[7], NULL, 0) % ns;
    if (argc > 8)
        victim_target = (size_t)strtoull(argv[8], NULL, 0) % nt;

    if (scan_dim < 0 || scan_dim > 1 || history_mode < 0 || history_mode > 2 ||
        train_reps <= 0 || probe_reps <= 0 || samples <= 0 || history_reps < 0) {
        fprintf(stderr, "invalid args\n");
        return 1;
    }

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }

    printf("timer=%s\n", timer.name);
    printf("targets=%zu sites=%zu scan_dim=%d history_mode=%d\n", nt, ns, scan_dim, history_mode);
    printf("victim_site=%zu victim_site_addr=0x%llx\n",
           victim_site,
           (unsigned long long)(uintptr_t)ibp_site_table[victim_site]);
    printf("victim_target=%zu victim_target_addr=0x%llx\n",
           victim_target,
           (unsigned long long)(uintptr_t)ibp_target_table[victim_target]);
    printf("train_reps=%d probe_reps=%d samples=%d history_reps=%d\n",
           train_reps, probe_reps, samples, history_reps);

    if (scan_dim == 0) {
        double base = measure_probe(&timer,
                                    victim_site,
                                    victim_site,
                                    victim_target,
                                    victim_target,
                                    history_mode,
                                    history_reps,
                                    train_reps,
                                    probe_reps,
                                    samples);

        printf("mode=target_scan\n");
        printf("idx,train_target_addr,base_ticks,attack_ticks,delta_ticks\n");
        for (size_t i = 0; i < nt; i++) {
            double attack;

            if (i == victim_target)
                continue;

            attack = measure_probe(&timer,
                                   victim_site,
                                   victim_site,
                                   i,
                                   victim_target,
                                   history_mode,
                                   history_reps,
                                   train_reps,
                                   probe_reps,
                                   samples);

            printf("%zu,0x%llx,%.6f,%.6f,%.6f\n",
                   i,
                   (unsigned long long)(uintptr_t)ibp_target_table[i],
                   base,
                   attack,
                   attack - base);
        }
    } else {
        double base = measure_probe(&timer,
                                    victim_site,
                                    victim_site,
                                    victim_target,
                                    victim_target,
                                    history_mode,
                                    history_reps,
                                    train_reps,
                                    probe_reps,
                                    samples);

        printf("mode=site_scan\n");
        printf("idx,train_site_addr,base_ticks,attack_ticks,delta_ticks\n");
        for (size_t i = 0; i < ns; i++) {
            double attack;

            if (i == victim_site)
                continue;

            attack = measure_probe(&timer,
                                   i,
                                   victim_site,
                                   victim_target,
                                   victim_target,
                                   history_mode,
                                   history_reps,
                                   train_reps,
                                   probe_reps,
                                   samples);

            printf("%zu,0x%llx,%.6f,%.6f,%.6f\n",
                   i,
                   (unsigned long long)(uintptr_t)ibp_site_table[i],
                   base,
                   attack,
                   attack - base);
        }
    }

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
