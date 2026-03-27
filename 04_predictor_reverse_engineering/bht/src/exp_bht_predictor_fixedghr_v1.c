#define _GNU_SOURCE
#include "bht_common.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __riscv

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

static size_t find_control_diff_pred_low(size_t victim,
                                         size_t history_idx,
                                         size_t alias_idx,
                                         size_t n)
{
    for (size_t step = 1; step < n; step++) {
        const size_t idx = (victim + step) % n;

        if (idx == victim || idx == history_idx || idx == alias_idx)
            continue;
        if (bht_same_selector_entry(victim, idx))
            continue;
        if (bht_same_pred_pc_low(victim, idx))
            continue;
        return idx;
    }
    return (victim + 1) % n;
}

static uint64_t run_predictor_episode(const struct timer_ctx *timer,
                                      size_t history_idx,
                                      uint64_t history_pattern,
                                      int history_bits,
                                      size_t victim,
                                      size_t attacker,
                                      int victim_prime_reps,
                                      int attacker_prime_reps,
                                      int attack_reps)
{
    bht_train_branch(history_idx, history_pattern, history_bits, victim, 1, victim_prime_reps);
    bht_train_branch(history_idx, history_pattern, history_bits, attacker, 1, attacker_prime_reps);
    bht_train_branch(history_idx, history_pattern, history_bits, attacker, 0, attack_reps);
    return bht_probe_branch(timer, history_idx, history_pattern, history_bits, victim, 1);
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    const size_t n = (size_t)bht_stub_count;
    size_t history_idx = 0;
    size_t victim;
    size_t alias_idx;
    size_t control_idx;
    size_t alias_step = 4;
    uint64_t history_pattern = 0x2aaaaaull;
    int history_bits = 22;
    int victim_prime_reps = 64;
    int attacker_prime_reps = 64;
    int attack_reps = 2;
    int samples = 2000;
    int batch_rounds = 32;
    uint64_t *alias_ticks;
    uint64_t *control_ticks;
    struct bht_tick_summary alias_summary;
    struct bht_tick_summary control_summary;

    if (n < 64) {
        fprintf(stderr, "need at least 64 BHT stubs, got %zu\n", n);
        return 1;
    }

    victim = n / 3;
    if (victim == history_idx)
        victim = (victim + 4) % n;

    if (argc > 1)
        alias_step = (size_t)strtoull(argv[1], NULL, 0);
    if (argc > 2)
        samples = atoi(argv[2]);
    if (argc > 3)
        batch_rounds = atoi(argv[3]);
    if (argc > 4)
        victim_prime_reps = atoi(argv[4]);
    if (argc > 5)
        attacker_prime_reps = atoi(argv[5]);
    if (argc > 6)
        attack_reps = atoi(argv[6]);
    if (argc > 7)
        history_pattern = strtoull(argv[7], NULL, 0);
    if (argc > 8)
        history_bits = atoi(argv[8]);
    if (argc > 9)
        victim = (size_t)strtoull(argv[9], NULL, 0) % n;
    if (argc > 10)
        history_idx = (size_t)strtoull(argv[10], NULL, 0) % n;
    else
        history_idx = choose_history_idx(victim, n);

    if (alias_step == 0 || samples <= 0 || batch_rounds <= 0 || victim_prime_reps <= 0 ||
        attacker_prime_reps <= 0 || attack_reps <= 0 ||
        history_bits <= 0 || history_bits > 63) {
        fprintf(stderr, "invalid arguments\n");
        return 1;
    }
    if ((alias_step % 4) != 0) {
        fprintf(stderr, "alias_step must preserve pc[6:3]; use a multiple of 4 stubs\n");
        return 1;
    }

    alias_idx = bht_find_step_index(victim, alias_step, n);
    if (alias_idx == history_idx)
        alias_idx = bht_find_step_index(alias_idx, 4, n);
    control_idx = find_control_diff_pred_low(victim, history_idx, alias_idx, n);

    if (victim == history_idx || alias_idx == history_idx || control_idx == history_idx ||
        alias_idx == victim || control_idx == victim || control_idx == alias_idx) {
        fprintf(stderr, "failed to choose distinct history/victim/alias/control indices\n");
        return 1;
    }

    alias_ticks = (uint64_t *)calloc((size_t)samples, sizeof(uint64_t));
    control_ticks = (uint64_t *)calloc((size_t)samples, sizeof(uint64_t));
    if (!alias_ticks || !control_ticks) {
        fprintf(stderr, "allocation failed\n");
        free(alias_ticks);
        free(control_ticks);
        return 1;
    }

    bht_try_pin_cpu0();
    bht_try_realtime();
    bht_try_nice();

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        free(alias_ticks);
        free(control_ticks);
        return 1;
    }

    bht_warm_branch(history_idx);
    bht_warm_branch(victim);
    bht_warm_branch(alias_idx);
    bht_warm_branch(control_idx);

    for (int s = 0; s < samples; s++) {
        uint64_t alias_total = 0;
        uint64_t control_total = 0;

        for (int r = 0; r < batch_rounds; r++) {
            if (((s + r) & 1) == 0) {
                control_total += run_predictor_episode(&timer,
                                                       history_idx,
                                                       history_pattern,
                                                       history_bits,
                                                       victim,
                                                       control_idx,
                                                       victim_prime_reps,
                                                       attacker_prime_reps,
                                                       attack_reps);
                alias_total += run_predictor_episode(&timer,
                                                     history_idx,
                                                     history_pattern,
                                                     history_bits,
                                                     victim,
                                                     alias_idx,
                                                     victim_prime_reps,
                                                     attacker_prime_reps,
                                                     attack_reps);
            } else {
                alias_total += run_predictor_episode(&timer,
                                                     history_idx,
                                                     history_pattern,
                                                     history_bits,
                                                     victim,
                                                     alias_idx,
                                                     victim_prime_reps,
                                                     attacker_prime_reps,
                                                     attack_reps);
                control_total += run_predictor_episode(&timer,
                                                       history_idx,
                                                       history_pattern,
                                                       history_bits,
                                                       victim,
                                                       control_idx,
                                                       victim_prime_reps,
                                                       attacker_prime_reps,
                                                       attack_reps);
            }
        }
        alias_ticks[s] = alias_total;
        control_ticks[s] = control_total;
    }

    bht_summarize_ticks(alias_ticks, samples, &alias_summary);
    bht_summarize_ticks(control_ticks, samples, &control_summary);

    printf("experiment=bht_predictor_fixedghr_v1\n");
    printf("timer=%s\n", timer.name);
    printf("alias_step=%zu samples=%d batch_rounds=%d victim_prime_reps=%d attacker_prime_reps=%d "
           "attack_reps=%d history_pattern=0x%llx history_bits=%d\n",
           alias_step,
           samples,
           batch_rounds,
           victim_prime_reps,
           attacker_prime_reps,
           attack_reps,
           (unsigned long long)history_pattern,
           history_bits);
    bht_print_stub_desc("history", history_idx);
    bht_print_stub_desc("victim", victim);
    bht_print_stub_desc("alias", alias_idx);
    bht_print_stub_desc("control", control_idx);
    printf("alias_relation    same_selector=%d same_pred_pc_low=%d same_pcindex10=%d\n",
           bht_same_selector_entry(victim, alias_idx),
           bht_same_pred_pc_low(victim, alias_idx),
           bht_pcindex10(victim) == bht_pcindex10(alias_idx));
    printf("control_relation  same_selector=%d same_pred_pc_low=%d same_pcindex10=%d\n",
           bht_same_selector_entry(victim, control_idx),
           bht_same_pred_pc_low(victim, control_idx),
           bht_pcindex10(victim) == bht_pcindex10(control_idx));
    printf("note=alias keeps identical pc[6:3] under fixed history; control intentionally changes pc[6:3]\n");
    printf("---- tick summary ----\n");
    bht_print_summary_row("control", &control_summary);
    bht_print_summary_row("alias", &alias_summary);
    printf("delta_mean_ticks=%.3f\n", alias_summary.mean - control_summary.mean);

    timer_close(&timer);
    free(alias_ticks);
    free(control_ticks);
    return 0;
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
