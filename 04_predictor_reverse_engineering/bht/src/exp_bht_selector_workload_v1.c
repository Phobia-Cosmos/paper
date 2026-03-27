#define _GNU_SOURCE
#include "bht_common.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifdef __riscv

enum run_kind {
    RUN_CONTROL = 0,
    RUN_ALIAS,
};

static enum run_kind parse_kind(const char *s)
{
    if (!s || !strcasecmp(s, "control"))
        return RUN_CONTROL;
    if (!strcasecmp(s, "alias"))
        return RUN_ALIAS;
    fprintf(stderr, "unknown kind: %s\n", s);
    exit(1);
}

static size_t choose_history_idx(size_t victim, size_t n)
{
    for (size_t idx = 1; idx < n; idx++) {
        if (idx == victim)
            continue;
        if (bht_same_selector_entry(victim, idx))
            continue;
        if (bht_same_pred_pc_low(victim, idx))
            continue;
        return idx;
    }
    return (victim + 1) % n;
}

static size_t find_control_same_pred_low(size_t victim,
                                         size_t history_idx,
                                         size_t alias_idx,
                                         size_t selector_step,
                                         size_t n)
{
    const size_t preferred_steps[] = {
        selector_step + 4,
        (selector_step > 4) ? (selector_step - 4) : 0,
        4,
        8,
    };

    for (size_t i = 0; i < sizeof(preferred_steps) / sizeof(preferred_steps[0]); i++) {
        const size_t step = preferred_steps[i];
        const size_t idx = (victim + step) % n;

        if (step == 0)
            continue;
        if (idx == victim || idx == history_idx || idx == alias_idx)
            continue;
        if (!bht_same_pred_pc_low(victim, idx))
            continue;
        if (bht_same_selector_entry(victim, idx))
            continue;
        return idx;
    }

    for (size_t step = 4; step < n; step += 4) {
        const size_t idx = (victim + step) % n;

        if (idx == victim || idx == history_idx || idx == alias_idx)
            continue;
        if (!bht_same_pred_pc_low(victim, idx))
            continue;
        if (bht_same_selector_entry(victim, idx))
            continue;
        return idx;
    }
    return (victim + 4) % n;
}

static void run_selector_episode(size_t history_idx,
                                 uint64_t history_pattern,
                                 int history_bits,
                                 size_t victim,
                                 size_t attacker,
                                 int victim_prime_reps,
                                 int attack_reps)
{
    uint64_t x = 1;

    bht_train_branch(history_idx, history_pattern, history_bits, victim, 1, victim_prime_reps);
    bht_train_branch(history_idx, history_pattern, history_bits, attacker, 0, attack_reps);
    bht_run_history_pattern(history_idx, history_pattern, history_bits);
    x = bht_call_stub_once(victim, x, 1);
    g_bht_sink += x;
}

int main(int argc, char **argv)
{
    const size_t n = (size_t)bht_stub_count;
    enum run_kind kind = RUN_ALIAS;
    size_t history_idx;
    size_t victim = n / 3;
    size_t alias_idx;
    size_t control_idx;
    size_t selector_step = 128;
    uint64_t history_pattern = 0x2aaaaaull;
    int history_bits = 22;
    int rounds = 500;
    int batch_rounds = 32;
    int victim_prime_reps = 64;
    int attack_reps = 64;
    size_t attacker_idx;

    if (n < 256) {
        fprintf(stderr, "need at least 256 BHT stubs, got %zu\n", n);
        return 1;
    }

    if (argc > 1)
        kind = parse_kind(argv[1]);
    if (argc > 2)
        selector_step = (size_t)strtoull(argv[2], NULL, 0);
    if (argc > 3)
        rounds = atoi(argv[3]);
    if (argc > 4)
        batch_rounds = atoi(argv[4]);
    if (argc > 5)
        victim_prime_reps = atoi(argv[5]);
    if (argc > 6)
        attack_reps = atoi(argv[6]);
    if (argc > 7)
        history_pattern = strtoull(argv[7], NULL, 0);
    if (argc > 8)
        history_bits = atoi(argv[8]);
    if (argc > 9)
        victim = (size_t)strtoull(argv[9], NULL, 0) % n;

    history_idx = choose_history_idx(victim, n);

    if (selector_step == 0 || rounds <= 0 || batch_rounds <= 0 ||
        victim_prime_reps <= 0 || attack_reps <= 0 ||
        history_bits <= 0 || history_bits > 63) {
        fprintf(stderr, "invalid arguments\n");
        return 1;
    }

    alias_idx = bht_find_step_index(victim, selector_step, n);
    if (alias_idx == history_idx)
        alias_idx = bht_find_step_index(alias_idx, 4, n);
    control_idx = find_control_same_pred_low(victim, history_idx, alias_idx, selector_step, n);
    attacker_idx = (kind == RUN_ALIAS) ? alias_idx : control_idx;

    bht_try_pin_cpu0();
    bht_try_realtime();
    bht_try_nice();

    bht_warm_branch(history_idx);
    bht_warm_branch(victim);
    bht_warm_branch(alias_idx);
    bht_warm_branch(control_idx);

    printf("experiment=bht_selector_workload_v1\n");
    printf("kind=%s selector_step=%zu rounds=%d batch_rounds=%d victim_prime_reps=%d attack_reps=%d history_pattern=0x%llx history_bits=%d\n",
           (kind == RUN_ALIAS) ? "alias" : "control",
           selector_step,
           rounds,
           batch_rounds,
           victim_prime_reps,
           attack_reps,
           (unsigned long long)history_pattern,
           history_bits);
    bht_print_stub_desc("history", history_idx);
    bht_print_stub_desc("victim", victim);
    bht_print_stub_desc("alias", alias_idx);
    bht_print_stub_desc("control", control_idx);

    for (int s = 0; s < rounds; s++) {
        for (int r = 0; r < batch_rounds; r++)
            run_selector_episode(history_idx,
                                 history_pattern,
                                 history_bits,
                                 victim,
                                 attacker_idx,
                                 victim_prime_reps,
                                 attack_reps);
    }

    printf("episodes=%llu\n", (unsigned long long)((uint64_t)rounds * (uint64_t)batch_rounds));
    return 0;
}

#else
int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}
#endif
