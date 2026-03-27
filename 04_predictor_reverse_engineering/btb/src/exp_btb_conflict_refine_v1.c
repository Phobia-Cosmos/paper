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

typedef uint64_t (*btb_repeat_fn)(uint64_t, uint64_t);
typedef uint64_t (*btb_timed_repeat_fn)(uint64_t, uint64_t, uint64_t *);

extern const uint64_t btb_stub_count;
extern void *btb_stub_table[];
extern btb_repeat_fn btb_repeat_table[];
extern btb_timed_repeat_fn btb_timed_repeat_table[];

static volatile uint64_t g_sink;

struct candidate {
    size_t idx;
    size_t ctrl_idx;
    uintptr_t addr;
    uintptr_t ctrl_addr;
    long stub_delta;
    unsigned idx10;
    unsigned row9;
    unsigned bit12;
    unsigned tag10;
    double ctrl_avg;
    double alias_avg;
    double delta;
};

enum pool_kind {
    POOL_ROW9_ONLY = 0,
    POOL_IDX10 = 1,
};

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

static inline uintptr_t stub_addr(size_t idx)
{
    return (uintptr_t)btb_stub_table[idx];
}

static inline unsigned stub_idx10(size_t idx)
{
    return (unsigned)((stub_addr(idx) >> 3) & 0x3ffu);
}

static inline unsigned stub_row9(size_t idx)
{
    return (unsigned)((stub_addr(idx) >> 3) & 0x1ffu);
}

static inline unsigned stub_bit12(size_t idx)
{
    return (unsigned)((stub_addr(idx) >> 12) & 0x1u);
}

static inline unsigned stub_tag10(size_t idx)
{
    const uintptr_t addr = stub_addr(idx);

    return (unsigned)((((addr >> 13) & 0x7fu) << 3) | (addr & 0x7u));
}

static inline int same_idx10(size_t a, size_t b)
{
    return stub_idx10(a) == stub_idx10(b);
}

static inline int same_row9(size_t a, size_t b)
{
    return stub_row9(a) == stub_row9(b);
}

static inline int is_row9_only_alias(size_t victim, size_t idx)
{
    return same_row9(victim, idx) && !same_idx10(victim, idx);
}

static inline uint64_t run_repeat_idx(size_t idx, uint64_t x, uint64_t reps)
{
    return btb_repeat_table[idx](x, reps);
}

static inline uint64_t run_timed_idx(size_t idx, uint64_t x, uint64_t reps, uint64_t *ticks)
{
    return btb_timed_repeat_table[idx](x, reps, ticks);
}

static void warm_stub(size_t idx)
{
    uint64_t x = 1;

    x = run_repeat_idx(idx, x, 4);
    g_sink += x;
}

static size_t build_pool(size_t victim, enum pool_kind kind, size_t *out, size_t limit)
{
    const size_t n = (size_t)btb_stub_count;
    size_t count = 0;

    for (size_t idx = 0; idx < n && count < limit; idx++) {
        if (idx == victim)
            continue;

        if (kind == POOL_IDX10) {
            if (same_idx10(victim, idx))
                out[count++] = idx;
            continue;
        }

        if (kind == POOL_ROW9_ONLY && is_row9_only_alias(victim, idx))
            out[count++] = idx;
    }

    return count;
}

static int is_good_control(size_t victim, size_t idx)
{
    if (idx == victim)
        return 0;
    if (same_idx10(victim, idx))
        return 0;
    if (same_row9(victim, idx))
        return 0;
    return 1;
}

static long choose_control(size_t victim, size_t alias, const unsigned char *used)
{
    const size_t n = (size_t)btb_stub_count;

    for (size_t step = 1; step < 64; step++) {
        if (alias + step < n && is_good_control(victim, alias + step) &&
            (!used || !used[alias + step]))
            return (long)(alias + step);
        if (alias >= step && is_good_control(victim, alias - step) &&
            (!used || !used[alias - step]))
            return (long)(alias - step);
    }

    for (size_t idx = 0; idx < n; idx++) {
        if (!is_good_control(victim, idx))
            continue;
        if (used && used[idx])
            continue;
        return (long)idx;
    }

    return -1;
}

static uint64_t run_probe_episode_batch(size_t victim,
                                        const size_t *attackers,
                                        size_t attacker_count,
                                        uint64_t self_train_reps,
                                        uint64_t attacker_reps,
                                        uint64_t probe_reps,
                                        int batch_rounds)
{
    uint64_t total = 0;
    uint64_t x = 1;

    for (int r = 0; r < batch_rounds; r++) {
        uint64_t ticks = 0;

        x = run_repeat_idx(victim, x, self_train_reps);
        for (size_t i = 0; i < attacker_count; i++)
            x = run_repeat_idx(attackers[i], x, attacker_reps);
        x = run_timed_idx(victim, x, probe_reps, &ticks);
        total += ticks;
    }

    g_sink += x;
    return total;
}

static int cmp_candidate_delta_desc(const void *a, const void *b)
{
    const struct candidate *ca = (const struct candidate *)a;
    const struct candidate *cb = (const struct candidate *)b;

    if (ca->delta < cb->delta)
        return 1;
    if (ca->delta > cb->delta)
        return -1;
    if (ca->idx > cb->idx)
        return 1;
    if (ca->idx < cb->idx)
        return -1;
    return 0;
}

static void print_stub_line(const char *tag, size_t idx)
{
    printf("%s\tidx=%zu\taddr=0x%llx\tpc_12_3=0x%03x\tpc_11_3=0x%03x\tbit12=%u\ttag10=0x%03x\n",
           tag,
           idx,
           (unsigned long long)stub_addr(idx),
           stub_idx10(idx),
           stub_row9(idx),
           stub_bit12(idx),
           stub_tag10(idx));
}

static void screen_pool(const char *pool_name,
                        size_t victim,
                        const size_t *pool,
                        size_t pool_count,
                        uint64_t self_train_reps,
                        uint64_t attacker_reps,
                        uint64_t probe_reps,
                        int samples,
                        int batch_rounds,
                        struct candidate *out)
{
    for (size_t i = 0; i < pool_count; i++) {
        const size_t alias = pool[i];
        const long ctrl_long = choose_control(victim, alias, NULL);
        uint64_t control_total = 0;
        uint64_t alias_total = 0;
        size_t ctrl_idx;
        size_t one_idx[1];

        if (ctrl_long < 0) {
            fprintf(stderr, "no control candidate for alias=%zu\n", alias);
            exit(1);
        }

        ctrl_idx = (size_t)ctrl_long;
        one_idx[0] = alias;

        warm_stub(victim);
        warm_stub(alias);
        warm_stub(ctrl_idx);

        for (int s = 0; s < samples; s++) {
            if ((s & 1) == 0) {
                const size_t ctrl_one[1] = { ctrl_idx };
                control_total += run_probe_episode_batch(victim,
                                                         ctrl_one,
                                                         1,
                                                         self_train_reps,
                                                         attacker_reps,
                                                         probe_reps,
                                                         batch_rounds);
                alias_total += run_probe_episode_batch(victim,
                                                       one_idx,
                                                       1,
                                                       self_train_reps,
                                                       attacker_reps,
                                                       probe_reps,
                                                       batch_rounds);
            } else {
                const size_t ctrl_one[1] = { ctrl_idx };
                alias_total += run_probe_episode_batch(victim,
                                                       one_idx,
                                                       1,
                                                       self_train_reps,
                                                       attacker_reps,
                                                       probe_reps,
                                                       batch_rounds);
                control_total += run_probe_episode_batch(victim,
                                                         ctrl_one,
                                                         1,
                                                         self_train_reps,
                                                         attacker_reps,
                                                         probe_reps,
                                                         batch_rounds);
            }
        }

        out[i].idx = alias;
        out[i].ctrl_idx = ctrl_idx;
        out[i].addr = stub_addr(alias);
        out[i].ctrl_addr = stub_addr(ctrl_idx);
        out[i].stub_delta = (long)alias - (long)victim;
        out[i].idx10 = stub_idx10(alias);
        out[i].row9 = stub_row9(alias);
        out[i].bit12 = stub_bit12(alias);
        out[i].tag10 = stub_tag10(alias);
        out[i].ctrl_avg = (double)control_total / (double)samples / (double)batch_rounds;
        out[i].alias_avg = (double)alias_total / (double)samples / (double)batch_rounds;
        out[i].delta = out[i].alias_avg - out[i].ctrl_avg;
    }

    qsort(out, pool_count, sizeof(*out), cmp_candidate_delta_desc);

    printf("\n== screen %s ==\n", pool_name);
    printf("rank\talias_idx\tctrl_idx\tdelta_stub\talias_pc_12_3\talias_pc_11_3\tbit12\ttag10\tctrl_pc_12_3\tctrl_pc_11_3\tctrl_avg\talias_avg\tdelta\n");
    for (size_t i = 0; i < pool_count; i++) {
        printf("%zu\t%zu\t%zu\t%ld\t0x%03x\t0x%03x\t%u\t0x%03x\t0x%03x\t0x%03x\t%.6f\t%.6f\t%.6f\n",
               i,
               out[i].idx,
               out[i].ctrl_idx,
               out[i].stub_delta,
               out[i].idx10,
               out[i].row9,
               out[i].bit12,
               out[i].tag10,
               stub_idx10(out[i].ctrl_idx),
               stub_row9(out[i].ctrl_idx),
               out[i].ctrl_avg,
               out[i].alias_avg,
               out[i].delta);
    }
}

static size_t build_pruned_prefix(size_t victim,
                                  const struct candidate *sorted,
                                  size_t sorted_count,
                                  size_t prefix_max,
                                  size_t *alias_out,
                                  size_t *control_out)
{
    const size_t n = (size_t)btb_stub_count;
    unsigned char *used_alias = (unsigned char *)calloc(n, 1);
    unsigned char *used_ctrl = (unsigned char *)calloc(n, 1);
    size_t count = 0;

    if (!used_alias || !used_ctrl) {
        fprintf(stderr, "oom\n");
        free(used_alias);
        free(used_ctrl);
        exit(1);
    }

    for (size_t i = 0; i < sorted_count && count < prefix_max; i++) {
        const size_t alias = sorted[i].idx;
        long ctrl_long;

        if (used_alias[alias])
            continue;

        ctrl_long = choose_control(victim, alias, used_ctrl);
        if (ctrl_long < 0)
            continue;

        alias_out[count] = alias;
        control_out[count] = (size_t)ctrl_long;
        used_alias[alias] = 1;
        used_ctrl[(size_t)ctrl_long] = 1;
        count++;
    }

    free(used_alias);
    free(used_ctrl);
    return count;
}

static void run_prefix_validation(const char *pool_name,
                                  size_t victim,
                                  const size_t *alias_list,
                                  const size_t *control_list,
                                  size_t prefix_count,
                                  uint64_t self_train_reps,
                                  uint64_t attacker_reps,
                                  uint64_t probe_reps,
                                  int samples,
                                  int batch_rounds)
{
    printf("\n== prefix %s ==\n", pool_name);
    printf("selected_alias\tcount=%zu\n", prefix_count);
    for (size_t i = 0; i < prefix_count; i++) {
        printf("alias[%zu]\tidx=%zu\tctrl=%zu\talias_pc_12_3=0x%03x\talias_pc_11_3=0x%03x\tctrl_pc_12_3=0x%03x\tctrl_pc_11_3=0x%03x\n",
               i,
               alias_list[i],
               control_list[i],
               stub_idx10(alias_list[i]),
               stub_row9(alias_list[i]),
               stub_idx10(control_list[i]),
               stub_row9(control_list[i]));
    }

    printf("k\tself_avg\tcontrol_avg\talias_avg\tdelta_alias_minus_control\tdelta_alias_minus_self\n");
    for (size_t k = 0; k <= prefix_count; k++) {
        uint64_t self_total = 0;
        uint64_t control_total = 0;
        uint64_t alias_total = 0;

        warm_stub(victim);
        for (size_t i = 0; i < k; i++) {
            warm_stub(alias_list[i]);
            warm_stub(control_list[i]);
        }

        for (int s = 0; s < samples; s++) {
            self_total += run_probe_episode_batch(victim,
                                                  NULL,
                                                  0,
                                                  self_train_reps,
                                                  attacker_reps,
                                                  probe_reps,
                                                  batch_rounds);
            if ((s & 1) == 0) {
                control_total += run_probe_episode_batch(victim,
                                                         control_list,
                                                         k,
                                                         self_train_reps,
                                                         attacker_reps,
                                                         probe_reps,
                                                         batch_rounds);
                alias_total += run_probe_episode_batch(victim,
                                                       alias_list,
                                                       k,
                                                       self_train_reps,
                                                       attacker_reps,
                                                       probe_reps,
                                                       batch_rounds);
            } else {
                alias_total += run_probe_episode_batch(victim,
                                                       alias_list,
                                                       k,
                                                       self_train_reps,
                                                       attacker_reps,
                                                       probe_reps,
                                                       batch_rounds);
                control_total += run_probe_episode_batch(victim,
                                                         control_list,
                                                         k,
                                                         self_train_reps,
                                                         attacker_reps,
                                                         probe_reps,
                                                         batch_rounds);
            }
        }

        {
            const double self_avg = (double)self_total / (double)samples / (double)batch_rounds;
            const double control_avg = (double)control_total / (double)samples / (double)batch_rounds;
            const double alias_avg = (double)alias_total / (double)samples / (double)batch_rounds;

            printf("%zu\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\n",
                   k,
                   self_avg,
                   control_avg,
                   alias_avg,
                   alias_avg - control_avg,
                   alias_avg - self_avg);
        }
    }
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    const size_t n = (size_t)btb_stub_count;
    size_t victim = 0;
    uint64_t self_train_reps = 1024;
    uint64_t attacker_reps = 64;
    uint64_t probe_reps = 1;
    int screen_samples = 200;
    int prefix_samples = 300;
    int batch_rounds = 16;
    size_t prefix_max = 8;
    size_t *row9_pool;
    size_t *idx10_pool;
    struct candidate *row9_screened;
    struct candidate *idx10_screened;
    size_t row9_count;
    size_t idx10_count;
    size_t *row9_prefix_alias;
    size_t *row9_prefix_ctrl;
    size_t *idx10_prefix_alias;
    size_t *idx10_prefix_ctrl;
    size_t row9_prefix_count;
    size_t idx10_prefix_count;

    if (n < 1024) {
        fprintf(stderr, "need at least 1024 stubs, got %zu\n", n);
        return 1;
    }

    victim = n / 3;

    if (argc > 1)
        victim = (size_t)strtoull(argv[1], NULL, 0) % n;
    if (argc > 2)
        self_train_reps = (uint64_t)strtoull(argv[2], NULL, 0);
    if (argc > 3)
        attacker_reps = (uint64_t)strtoull(argv[3], NULL, 0);
    if (argc > 4)
        screen_samples = atoi(argv[4]);
    if (argc > 5)
        prefix_samples = atoi(argv[5]);
    if (argc > 6)
        batch_rounds = atoi(argv[6]);
    if (argc > 7)
        prefix_max = (size_t)strtoull(argv[7], NULL, 0);
    if (argc > 8)
        probe_reps = (uint64_t)strtoull(argv[8], NULL, 0);

    if (self_train_reps == 0 || attacker_reps == 0 || probe_reps == 0 ||
        screen_samples <= 0 || prefix_samples <= 0 || batch_rounds <= 0 ||
        prefix_max == 0) {
        fprintf(stderr, "invalid arguments\n");
        return 1;
    }

    row9_pool = (size_t *)calloc(n, sizeof(*row9_pool));
    idx10_pool = (size_t *)calloc(n, sizeof(*idx10_pool));
    row9_screened = (struct candidate *)calloc(n, sizeof(*row9_screened));
    idx10_screened = (struct candidate *)calloc(n, sizeof(*idx10_screened));
    row9_prefix_alias = (size_t *)calloc(prefix_max, sizeof(*row9_prefix_alias));
    row9_prefix_ctrl = (size_t *)calloc(prefix_max, sizeof(*row9_prefix_ctrl));
    idx10_prefix_alias = (size_t *)calloc(prefix_max, sizeof(*idx10_prefix_alias));
    idx10_prefix_ctrl = (size_t *)calloc(prefix_max, sizeof(*idx10_prefix_ctrl));
    if (!row9_pool || !idx10_pool || !row9_screened || !idx10_screened ||
        !row9_prefix_alias || !row9_prefix_ctrl || !idx10_prefix_alias || !idx10_prefix_ctrl) {
        fprintf(stderr, "oom\n");
        free(row9_pool);
        free(idx10_pool);
        free(row9_screened);
        free(idx10_screened);
        free(row9_prefix_alias);
        free(row9_prefix_ctrl);
        free(idx10_prefix_alias);
        free(idx10_prefix_ctrl);
        return 1;
    }

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if (timer_backend_enable_rdcycle_via_perf_mmap(&timer) != 0) {
        fprintf(stderr, "failed to enable rdcycle via perf mmap\n");
        free(row9_pool);
        free(idx10_pool);
        free(row9_screened);
        free(idx10_screened);
        free(row9_prefix_alias);
        free(row9_prefix_ctrl);
        free(idx10_prefix_alias);
        free(idx10_prefix_ctrl);
        return 1;
    }

    row9_count = build_pool(victim, POOL_ROW9_ONLY, row9_pool, n);
    idx10_count = build_pool(victim, POOL_IDX10, idx10_pool, n);

    printf("timer\trdcycle_inside_probe\n");
    printf("btb_stub_count\t%zu\n", n);
    printf("victim\t%zu\n", victim);
    print_stub_line("victim_info", victim);
    printf("self_train_reps\t%llu\n", (unsigned long long)self_train_reps);
    printf("attacker_reps\t%llu\n", (unsigned long long)attacker_reps);
    printf("probe_reps\t%llu\n", (unsigned long long)probe_reps);
    printf("screen_samples\t%d\n", screen_samples);
    printf("prefix_samples\t%d\n", prefix_samples);
    printf("batch_rounds\t%d\n", batch_rounds);
    printf("prefix_max\t%zu\n", prefix_max);
    printf("row9_pool_count\t%zu\n", row9_count);
    printf("idx10_pool_count\t%zu\n", idx10_count);

    screen_pool("row9_only", victim, row9_pool, row9_count,
                self_train_reps, attacker_reps, probe_reps,
                screen_samples, batch_rounds, row9_screened);
    screen_pool("idx10", victim, idx10_pool, idx10_count,
                self_train_reps, attacker_reps, probe_reps,
                screen_samples, batch_rounds, idx10_screened);

    row9_prefix_count = build_pruned_prefix(victim,
                                            row9_screened,
                                            row9_count,
                                            prefix_max,
                                            row9_prefix_alias,
                                            row9_prefix_ctrl);
    idx10_prefix_count = build_pruned_prefix(victim,
                                             idx10_screened,
                                             idx10_count,
                                             prefix_max,
                                             idx10_prefix_alias,
                                             idx10_prefix_ctrl);

    run_prefix_validation("row9_only",
                          victim,
                          row9_prefix_alias,
                          row9_prefix_ctrl,
                          row9_prefix_count,
                          self_train_reps,
                          attacker_reps,
                          probe_reps,
                          prefix_samples,
                          batch_rounds);
    run_prefix_validation("idx10",
                          victim,
                          idx10_prefix_alias,
                          idx10_prefix_ctrl,
                          idx10_prefix_count,
                          self_train_reps,
                          attacker_reps,
                          probe_reps,
                          prefix_samples,
                          batch_rounds);

    free(row9_pool);
    free(idx10_pool);
    free(row9_screened);
    free(idx10_screened);
    free(row9_prefix_alias);
    free(row9_prefix_ctrl);
    free(idx10_prefix_alias);
    free(idx10_prefix_ctrl);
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
