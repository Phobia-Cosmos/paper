#define _GNU_SOURCE
#include "timer_backend.h"

#include <errno.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

#ifdef __riscv

typedef uint64_t (*btb_stub_fn)(uint64_t);

extern const uint64_t btb_stub_count;
extern btb_stub_fn btb_stub_table[];

static volatile uint64_t g_sink;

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

static inline uint64_t call_stub_once(size_t idx, uint64_t x)
{
    return btb_stub_table[idx](x);
}

static void run_stub_reps(size_t idx, int reps)
{
    uint64_t x = 1;

    for (int i = 0; i < reps; i++)
        x = call_stub_once(idx, x);
    g_sink += x;
}

static void run_index_list(const size_t *idxs, size_t count, int reps)
{
    for (size_t i = 0; i < count; i++)
        run_stub_reps(idxs[i], reps);
}

static int idx_in_list(const size_t *idxs, size_t count, size_t idx)
{
    for (size_t i = 0; i < count; i++) {
        if (idxs[i] == idx)
            return 1;
    }
    return 0;
}

static size_t build_row9_only_list(size_t victim, size_t n, size_t limit, size_t *out)
{
    size_t count = 0;

    for (size_t mul = 1; count < limit; mul += 2) {
        const size_t delta = mul * 64;
        int any = 0;

        if (delta > victim && victim + delta >= n)
            break;

        if (victim >= delta) {
            out[count++] = victim - delta;
            any = 1;
            if (count >= limit)
                break;
        }
        if (victim + delta < n) {
            out[count++] = victim + delta;
            any = 1;
            if (count >= limit)
                break;
        }
        if (!any)
            break;
    }

    return count;
}

static size_t build_idx10_list(size_t victim, size_t n, size_t limit, size_t *out)
{
    size_t count = 0;

    for (size_t mul = 1; count < limit; mul++) {
        const size_t delta = mul * 128;
        int any = 0;

        if (delta > victim && victim + delta >= n)
            break;

        if (victim >= delta) {
            out[count++] = victim - delta;
            any = 1;
            if (count >= limit)
                break;
        }
        if (victim + delta < n) {
            out[count++] = victim + delta;
            any = 1;
            if (count >= limit)
                break;
        }
        if (!any)
            break;
    }

    return count;
}

static size_t build_control_list(size_t victim,
                                 size_t n,
                                 const size_t *blocked,
                                 size_t blocked_count,
                                 size_t limit,
                                 size_t *out)
{
    size_t count = 0;

    for (size_t idx = 0; idx < n && count < limit; idx++) {
        if (idx == victim)
            continue;
        if ((idx % 64) == (victim % 64))
            continue;
        if (idx_in_list(blocked, blocked_count, idx))
            continue;
        out[count++] = idx;
    }

    return count;
}

static uint64_t run_probe_episode_batch(const struct timer_ctx *timer,
                                        size_t victim,
                                        const size_t *attackers,
                                        size_t attacker_count,
                                        int self_train_reps,
                                        int attacker_reps,
                                        int batch_rounds)
{
    uint64_t total = 0;
    uint64_t x = 1;

    for (int r = 0; r < batch_rounds; r++) {
        uint64_t t0;

        run_stub_reps(victim, self_train_reps);
        run_index_list(attackers, attacker_count, attacker_reps);
        t0 = timer_read(timer);
        x = call_stub_once(victim, x);
        total += timer_read(timer) - t0;
    }

    g_sink += x;
    return total;
}

static void warm_indices(const size_t *idxs, size_t count)
{
    for (size_t i = 0; i < count; i++)
        run_stub_reps(idxs[i], 4);
}

static void print_list(const char *tag, const size_t *idxs, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        const uintptr_t addr = (uintptr_t)btb_stub_table[idxs[i]];
        printf("%s[%zu]=%zu addr=0x%llx pc_12_3=0x%03llx pc_11_3=0x%03llx\n",
               tag,
               i,
               idxs[i],
               (unsigned long long)addr,
               (unsigned long long)((addr >> 3) & 0x3ffull),
               (unsigned long long)((addr >> 3) & 0x1ffull));
    }
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    const size_t n = (size_t)btb_stub_count;
    size_t victim = 0;
    size_t max_k = 8;
    int self_train_reps = 1024;
    int attacker_reps = 64;
    int samples = 2000;
    int batch_rounds = 32;
    size_t *row9_list;
    size_t *idx10_list;
    size_t *control_list;
    size_t row9_count;
    size_t idx10_count;
    size_t control_count;
    size_t alloc_count;

    if (n < 1024) {
        fprintf(stderr, "need at least 1024 stubs, got %zu\n", n);
        return 1;
    }

    victim = n / 3;

    if (argc > 1)
        victim = (size_t)strtoull(argv[1], NULL, 0) % n;
    if (argc > 2)
        max_k = (size_t)strtoull(argv[2], NULL, 0);
    if (argc > 3)
        self_train_reps = atoi(argv[3]);
    if (argc > 4)
        attacker_reps = atoi(argv[4]);
    if (argc > 5)
        samples = atoi(argv[5]);
    if (argc > 6)
        batch_rounds = atoi(argv[6]);

    if (max_k == 0 || self_train_reps <= 0 || attacker_reps <= 0 ||
        samples <= 0 || batch_rounds <= 0) {
        fprintf(stderr, "invalid arguments\n");
        return 1;
    }

    alloc_count = max_k + 8;
    row9_list = (size_t *)calloc(alloc_count, sizeof(*row9_list));
    idx10_list = (size_t *)calloc(alloc_count, sizeof(*idx10_list));
    control_list = (size_t *)calloc(alloc_count, sizeof(*control_list));
    if (!row9_list || !idx10_list || !control_list) {
        fprintf(stderr, "oom\n");
        free(row9_list);
        free(idx10_list);
        free(control_list);
        return 1;
    }

    row9_count = build_row9_only_list(victim, n, alloc_count, row9_list);
    idx10_count = build_idx10_list(victim, n, alloc_count, idx10_list);
    {
        size_t *blocked = (size_t *)calloc(1 + row9_count + idx10_count, sizeof(*blocked));
        size_t pos = 0;

        if (!blocked) {
            fprintf(stderr, "oom\n");
            free(row9_list);
            free(idx10_list);
            free(control_list);
            return 1;
        }

        blocked[pos++] = victim;
        for (size_t i = 0; i < row9_count; i++)
            blocked[pos++] = row9_list[i];
        for (size_t i = 0; i < idx10_count; i++)
            blocked[pos++] = idx10_list[i];

        control_count = build_control_list(victim, n, blocked, pos, alloc_count, control_list);
        free(blocked);
    }

    if (row9_count < max_k || idx10_count < max_k || control_count < max_k) {
        fprintf(stderr,
                "not enough candidates: row9=%zu idx10=%zu control=%zu need=%zu\n",
                row9_count,
                idx10_count,
                control_count,
                max_k);
        free(row9_list);
        free(idx10_list);
        free(control_list);
        return 1;
    }

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        free(row9_list);
        free(idx10_list);
        free(control_list);
        return 1;
    }

    warm_indices(&victim, 1);
    warm_indices(row9_list, max_k);
    warm_indices(idx10_list, max_k);
    warm_indices(control_list, max_k);

    {
        const uintptr_t victim_addr = (uintptr_t)btb_stub_table[victim];
        printf("timer=%s\n", timer.name);
        printf("btb_stub_count=%zu\n", n);
        printf("victim=%zu addr=0x%llx pc_12_3=0x%03llx pc_11_3=0x%03llx\n",
               victim,
               (unsigned long long)victim_addr,
               (unsigned long long)((victim_addr >> 3) & 0x3ffull),
               (unsigned long long)((victim_addr >> 3) & 0x1ffull));
        printf("self_train_reps=%d attacker_reps=%d samples=%d batch_rounds=%d max_k=%zu\n",
               self_train_reps,
               attacker_reps,
               samples,
               batch_rounds,
               max_k);
        print_list("row9_only", row9_list, max_k);
        print_list("idx10", idx10_list, max_k);
        print_list("control", control_list, max_k);
        printf("\n");
        printf("k,control_avg,row9_avg,idx10_avg,row9_minus_control,idx10_minus_control,idx10_minus_row9,row9_minus_control_per_round,idx10_minus_control_per_round,idx10_minus_row9_per_round\n");
    }

    for (size_t k = 0; k <= max_k; k++) {
        uint64_t control_total = 0;
        uint64_t row9_total = 0;
        uint64_t idx10_total = 0;

        for (int s = 0; s < samples; s++) {
            control_total += run_probe_episode_batch(&timer,
                                                     victim,
                                                     control_list,
                                                     k,
                                                     self_train_reps,
                                                     attacker_reps,
                                                     batch_rounds);
            row9_total += run_probe_episode_batch(&timer,
                                                  victim,
                                                  row9_list,
                                                  k,
                                                  self_train_reps,
                                                  attacker_reps,
                                                  batch_rounds);
            idx10_total += run_probe_episode_batch(&timer,
                                                   victim,
                                                   idx10_list,
                                                   k,
                                                   self_train_reps,
                                                   attacker_reps,
                                                   batch_rounds);
        }

        {
            const double control_avg = (double)control_total / (double)samples;
            const double row9_avg = (double)row9_total / (double)samples;
            const double idx10_avg = (double)idx10_total / (double)samples;
            const double row9_delta = row9_avg - control_avg;
            const double idx10_delta = idx10_avg - control_avg;
            const double idx10_vs_row9 = idx10_avg - row9_avg;

            printf("%zu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                   k,
                   control_avg,
                   row9_avg,
                   idx10_avg,
                   row9_delta,
                   idx10_delta,
                   idx10_vs_row9,
                   row9_delta / (double)batch_rounds,
                   idx10_delta / (double)batch_rounds,
                   idx10_vs_row9 / (double)batch_rounds);
        }
    }

    timer_close(&timer);
    free(row9_list);
    free(idx10_list);
    free(control_list);
    return 0;
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
