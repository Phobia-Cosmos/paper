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
 *   Characterize BTB replacement behavior after candidate aliases are known.
 *
 * Method:
 *   Build short training sequences (AB, ABC, ABA, BCA, CAB...) and measure
 *   victim probe latency change against baseline. Different sequence-dependent
 *   deltas can hint replacement pressure/order effects.
 *
 * Main pipeline:
 *   (1) choose victim + three attacker candidates
 *   (2) run fixed sequence experiments
 *   (3) print per-sequence deltas vs baseline
 */

typedef uint64_t (*btb_stub_fn)(uint64_t);

extern const uint64_t btb_stub_count;
extern btb_stub_fn btb_stub_table[];

static volatile uint64_t g_sink;

static inline uint64_t call_stub_once(size_t idx, uint64_t x)
{
    /* One call into a branch stub to influence predictor state. */
    return btb_stub_table[idx](x);
}

static void run_stub_reps(size_t idx, int reps)
{
    /* Repeat for stronger state imprint before timed probe. */
    uint64_t x = 1;
    for (int i = 0; i < reps; i++)
        x = call_stub_once(idx, x);
    g_sink += x;
}

static double measure_seq_probe(const struct timer_ctx *t,
                                size_t s0,
                                size_t s1,
                                size_t s2,
                                size_t probe_idx,
                                int train_reps,
                                int probe_reps,
                                int samples)
{
    /* Sequence training primitive used by all replacement probes. */
    uint64_t total = 0;

    for (int s = 0; s < samples; s++) {
        uint64_t t0;
        uint64_t t1;

        run_stub_reps(s0, train_reps);
        run_stub_reps(s1, train_reps);
        run_stub_reps(s2, train_reps);

        t0 = timer_read(t);
        run_stub_reps(probe_idx, probe_reps);
        t1 = timer_read(t);

        total += (t1 - t0);
    }

    return (double)total / (double)samples / (double)probe_reps;
}

static size_t pick_pad_idx(size_t n, size_t victim, size_t a, size_t b, size_t c)
{
    /* Pick a non-overlapping filler index for balanced sequence length. */
    size_t idx = (victim + 1) % n;
    while (idx == victim || idx == a || idx == b || idx == c)
        idx = (idx + 1) % n;
    return idx;
}

static void print_stub_info(const char *tag, size_t idx)
{
    printf("%s_idx=%zu %s_addr=0x%llx\n",
           tag,
           idx,
           tag,
           (unsigned long long)(uintptr_t)btb_stub_table[idx]);
}

int main(int argc, char **argv)
{
    /*
     * Ordered flow:
     *   A) parse or derive victim/A/B/C indices
     *   B) sanity-check uniqueness
     *   C) run baseline and multiple sequence probes
     *   D) emit per-sequence delta table
     */
    struct timer_ctx timer;
    size_t n = (size_t)btb_stub_count;
    size_t victim;
    size_t a;
    size_t b;
    size_t c;
    size_t pad;
    int train_reps = 1024;
    int probe_reps = 64;
    int samples = 120;

    double base_v;
    double ab_v;
    double abc_v;
    double aba_v;
    double bca_v;
    double cab_v;
    double abc_a;
    double abc_b;

    if (n < 16) {
        fprintf(stderr, "btb_stub_count too small: %zu\n", n);
        return 1;
    }

    victim = n / 3;
    a = (victim + 17) % n;
    b = (victim + 53) % n;
    c = (victim + 97) % n;

    if (argc > 1)
        victim = (size_t)strtoull(argv[1], NULL, 0) % n;
    if (argc > 2)
        a = (size_t)strtoull(argv[2], NULL, 0) % n;
    if (argc > 3)
        b = (size_t)strtoull(argv[3], NULL, 0) % n;
    if (argc > 4)
        c = (size_t)strtoull(argv[4], NULL, 0) % n;
    if (argc > 5)
        train_reps = atoi(argv[5]);
    if (argc > 6)
        probe_reps = atoi(argv[6]);
    if (argc > 7)
        samples = atoi(argv[7]);

    if (train_reps <= 0 || probe_reps <= 0 || samples <= 0) {
        fprintf(stderr, "invalid numeric args\n");
        return 1;
    }

    if (victim == a || victim == b || victim == c || a == b || a == c || b == c) {
        fprintf(stderr, "victim/a/b/c must be distinct\n");
        return 1;
    }

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }

    pad = pick_pad_idx(n, victim, a, b, c);

    printf("timer=%s\n", timer.name);
    printf("btb_stub_count=%zu\n", n);
    print_stub_info("victim", victim);
    print_stub_info("a", a);
    print_stub_info("b", b);
    print_stub_info("c", c);
    print_stub_info("pad", pad);
    printf("train_reps=%d probe_reps=%d samples=%d\n", train_reps, probe_reps, samples);

    base_v = measure_seq_probe(&timer, victim, pad, pad, victim,
                               train_reps, probe_reps, samples);
    ab_v = measure_seq_probe(&timer, a, b, pad, victim,
                             train_reps, probe_reps, samples);
    abc_v = measure_seq_probe(&timer, a, b, c, victim,
                              train_reps, probe_reps, samples);
    aba_v = measure_seq_probe(&timer, a, b, a, victim,
                              train_reps, probe_reps, samples);
    bca_v = measure_seq_probe(&timer, b, c, a, victim,
                              train_reps, probe_reps, samples);
    cab_v = measure_seq_probe(&timer, c, a, b, victim,
                              train_reps, probe_reps, samples);
    abc_a = measure_seq_probe(&timer, a, b, c, a,
                              train_reps, probe_reps, samples);
    abc_b = measure_seq_probe(&timer, a, b, c, b,
                              train_reps, probe_reps, samples);

    printf("seq,probe_idx,avg_ticks_per_probe,delta_vs_base_v\n");
    printf("BASE_V,%zu,%.6f,%.6f\n", victim, base_v, 0.0);
    printf("AB_V,%zu,%.6f,%.6f\n", victim, ab_v, ab_v - base_v);
    printf("ABC_V,%zu,%.6f,%.6f\n", victim, abc_v, abc_v - base_v);
    printf("ABA_V,%zu,%.6f,%.6f\n", victim, aba_v, aba_v - base_v);
    printf("BCA_V,%zu,%.6f,%.6f\n", victim, bca_v, bca_v - base_v);
    printf("CAB_V,%zu,%.6f,%.6f\n", victim, cab_v, cab_v - base_v);
    printf("ABC_A,%zu,%.6f,%.6f\n", a, abc_a, abc_a - base_v);
    printf("ABC_B,%zu,%.6f,%.6f\n", b, abc_b, abc_b - base_v);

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
