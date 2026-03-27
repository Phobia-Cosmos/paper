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

static int same_period_class(size_t victim, size_t idx, size_t period)
{
    if (period == 0)
        return 0;
    return (victim % period) == (idx % period);
}

static size_t build_alias_list(size_t victim, size_t period, size_t n,
                               size_t limit, size_t *out)
{
    size_t count = 0;

    for (size_t mul = 1; count < limit; mul++) {
        const size_t delta = mul * period;
        int any = 0;

        // TODO：这里的delta,victim, n都是什么意思？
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
                                 size_t period,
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
        // TODO：这两个if判断的是什么？为什么要判断这个？
        if (idx_in_list(blocked, blocked_count, idx))
            continue;
        if (same_period_class(victim, idx, period))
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
                                        const size_t *l0_scrub,
                                        size_t l0_scrub_count,
                                        int l0_scrub_reps,
                                        int batch_rounds)
{
    uint64_t total = 0;
    uint64_t x = 1;

    for (int r = 0; r < batch_rounds; r++) {
        uint64_t t0;

        run_stub_reps(victim, self_train_reps);
        run_index_list(attackers, attacker_count, attacker_reps);
        run_index_list(l0_scrub, l0_scrub_count, l0_scrub_reps);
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
    printf("%s_count=%zu\n", tag, count);
    for (size_t i = 0; i < count; i++) {
        printf("%s[%zu]=%zu addr=0x%llx\n",
               tag,
               i,
               idxs[i],
               (unsigned long long)(uintptr_t)btb_stub_table[idxs[i]]);
    }
}

// TODO：这里每一个输入参数的意义都是什么，详细解释一下。我们现在L0BTB是关闭的 这个参数删除掉，保证我们的代码尽可能的精简
int main(int argc, char **argv)
{
    struct timer_ctx timer;
    const size_t n = (size_t)btb_stub_count;
    size_t victim = 0;
    size_t period = 128;
    size_t max_alias = 4;
    size_t max_candidates = 64;
    size_t alias_count;
    size_t control_count;
    size_t l0_scrub_target = 24;
    int self_train_reps = 256;
    int attacker_reps = 4;
    int l0_scrub_reps = 1;
    int samples = 4000;
    int batch_rounds = 32;
    size_t *alias_list;
    size_t *control_list;
    size_t *l0_scrub_list;

    // TODO：为什么需要至少256个stub？这些stub都是用来做BTB entry evict的吗？
    if (n < 256) {
        fprintf(stderr, "need at least 256 stubs, got %zu\n", n);
        return 1;
    }

    victim = n / 3;

    if (argc > 1)
        period = (size_t)strtoull(argv[1], NULL, 0);
    if (argc > 2)
        victim = (size_t)strtoull(argv[2], NULL, 0) % n;
    if (argc > 3)
        max_alias = (size_t)strtoull(argv[3], NULL, 0);
    if (argc > 4)
        self_train_reps = atoi(argv[4]);
    if (argc > 5)
        attacker_reps = atoi(argv[5]);
    if (argc > 6)
        l0_scrub_target = (size_t)strtoull(argv[6], NULL, 0);
    if (argc > 7)
        samples = atoi(argv[7]);
    if (argc > 8)
        l0_scrub_reps = atoi(argv[8]);
    if (argc > 9)
        batch_rounds = atoi(argv[9]);

    if (period == 0 || max_alias == 0 || self_train_reps <= 0 ||
        attacker_reps <= 0 || l0_scrub_reps <= 0 || samples <= 0 ||
        batch_rounds <= 0) {
        fprintf(stderr, "invalid arguments\n");
        return 1;
    }

    if (max_candidates < max_alias)
        max_candidates = max_alias;
    if (l0_scrub_target > max_candidates)
        max_candidates = l0_scrub_target;

    alias_list = (size_t *)calloc(max_candidates, sizeof(*alias_list));
    control_list = (size_t *)calloc(max_candidates, sizeof(*control_list));
    l0_scrub_list = (size_t *)calloc(max_candidates, sizeof(*l0_scrub_list));
    if (!alias_list || !control_list || !l0_scrub_list) {
        fprintf(stderr, "oom\n");
        free(alias_list);
        free(control_list);
        free(l0_scrub_list);
        return 1;
    }

    alias_count = build_alias_list(victim, period, n, max_candidates, alias_list);
    if (alias_count == 0) {
        fprintf(stderr, "no alias candidates for period=%zu around victim=%zu\n",
                period, victim);
        free(alias_list);
        free(control_list);
        free(l0_scrub_list);
        return 1;
    }
    if (max_alias > alias_count)
        max_alias = alias_count;

    control_count = build_control_list(victim,
                                       period,
                                       n,
                                       alias_list,
                                       alias_count,
                                       max_candidates,
                                       control_list);
    if (control_count < max_alias) {
        fprintf(stderr, "not enough control candidates (need %zu, got %zu)\n",
                max_alias, control_count);
        free(alias_list);
        free(control_list);
        free(l0_scrub_list);
        return 1;
    }

    {
        size_t blocked_count = alias_count + control_count + 1;
        size_t *blocked = (size_t *)calloc(blocked_count, sizeof(*blocked));
        size_t pos = 0;

        if (!blocked) {
            fprintf(stderr, "oom\n");
            free(alias_list);
            free(control_list);
            free(l0_scrub_list);
            return 1;
        }

        blocked[pos++] = victim;
        for (size_t i = 0; i < alias_count; i++)
            blocked[pos++] = alias_list[i];
        for (size_t i = 0; i < control_count; i++)
            blocked[pos++] = control_list[i];

        l0_scrub_target = build_control_list(victim,
                                             period,
                                             n,
                                             blocked,
                                             pos,
                                             l0_scrub_target,
                                             l0_scrub_list);
        free(blocked);
    }

    if (l0_scrub_target < 16) {
        fprintf(stderr, "warning: only %zu L0 scrub branches; L0 BTB eviction may be weak\n",
                l0_scrub_target);
    }

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        free(alias_list);
        free(control_list);
        free(l0_scrub_list);
        return 1;
    }

    warm_indices(&victim, 1);
    warm_indices(alias_list, alias_count);
    warm_indices(control_list, control_count);
    warm_indices(l0_scrub_list, l0_scrub_target);

    printf("timer=%s\n", timer.name);
    printf("btb_stub_count=%zu\n", n);
    printf("victim=%zu victim_addr=0x%llx\n",
           victim,
           (unsigned long long)(uintptr_t)btb_stub_table[victim]);
    printf("period=%zu victim_mod_period=%zu\n", period, victim % period);
    printf("self_train_reps=%d attacker_reps=%d l0_scrub_reps=%d samples=%d batch_rounds=%d\n",
           self_train_reps,
           attacker_reps,
           l0_scrub_reps,
           samples,
           batch_rounds);
    print_list("alias", alias_list, alias_count);
    print_list("control", control_list, control_count);
    print_list("l0_scrub", l0_scrub_list, l0_scrub_target);
    printf("\n");
    printf("k,control_avg_ticks,alias_avg_ticks,delta_alias_minus_control,control_avg_ticks_per_round,alias_avg_ticks_per_round,delta_alias_minus_control_per_round\n");

    for (size_t k = 0; k <= max_alias; k++) {
        uint64_t control_total = 0;
        uint64_t alias_total = 0;

        for (int s = 0; s < samples; s++) {
            control_total += run_probe_episode_batch(&timer,
                                                     victim,
                                                     control_list,
                                                     k,
                                                     self_train_reps,
                                                     attacker_reps,
                                                     l0_scrub_list,
                                                     l0_scrub_target,
                                                     l0_scrub_reps,
                                                     batch_rounds);
            alias_total += run_probe_episode_batch(&timer,
                                                   victim,
                                                   alias_list,
                                                   k,
                                                   self_train_reps,
                                                   attacker_reps,
                                                   l0_scrub_list,
                                                   l0_scrub_target,
                                                   l0_scrub_reps,
                                                   batch_rounds);
        }

        {
            const double control_avg = (double)control_total / (double)samples;
            const double alias_avg = (double)alias_total / (double)samples;
            const double delta_avg = alias_avg - control_avg;

            printf("%zu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                   k,
                   control_avg,
                   alias_avg,
                   delta_avg,
                   control_avg / (double)batch_rounds,
                   alias_avg / (double)batch_rounds,
                   delta_avg / (double)batch_rounds);
        }
    }

    timer_close(&timer);
    free(alias_list);
    free(control_list);
    free(l0_scrub_list);
    return 0;
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
