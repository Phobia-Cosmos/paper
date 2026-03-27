#define _GNU_SOURCE
#include "bht_common.h"
#include "paper_perf_helpers.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __riscv

struct perf_agg {
    double sum[PERF_IDX_NR];
    int supported[PERF_IDX_NR];
    uint64_t probe_total_ticks;
};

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

static uint64_t run_predictor_batch(const struct timer_ctx *timer,
                                    size_t history_idx,
                                    uint64_t history_pattern,
                                    int history_bits,
                                    size_t victim,
                                    size_t attacker,
                                    int victim_prime_reps,
                                    int attacker_prime_reps,
                                    int attack_reps,
                                    int batch_rounds)
{
    uint64_t total = 0;

    for (int r = 0; r < batch_rounds; r++)
        total += run_predictor_episode(timer,
                                       history_idx,
                                       history_pattern,
                                       history_bits,
                                       victim,
                                       attacker,
                                       victim_prime_reps,
                                       attacker_prime_reps,
                                       attack_reps);
    return total;
}

static void perf_agg_add(struct perf_agg *agg,
                         const struct perf_session *ps,
                         uint64_t probe_ticks)
{
    agg->probe_total_ticks += probe_ticks;
    for (size_t i = 0; i < PERF_IDX_NR; i++) {
        const double v = perf_value(ps, (enum perf_counter_idx)i);

        if (v < 0.0)
            continue;
        agg->sum[i] += v;
        agg->supported[i] = 1;
    }
}

static double perf_agg_avg(const struct perf_agg *agg,
                           enum perf_counter_idx idx,
                           int rounds)
{
    if (!agg->supported[idx] || rounds <= 0)
        return -1.0;
    return agg->sum[idx] / (double)rounds;
}

static void print_header(void)
{
    printf("kind\trounds\tbatch_rounds\tprobe_total_ticks\tprobe_avg_ticks\t");
    print_perf_table_header();
}

static void print_row(const char *kind,
                      const struct perf_agg *agg,
                      int rounds,
                      int batch_rounds)
{
    struct perf_session fake;

    memset(&fake, 0, sizeof(fake));
    for (size_t i = 0; i < PERF_IDX_NR; i++) {
        fake.ctrs[i].supported = agg->supported[i];
        fake.ctrs[i].scaled_value = perf_agg_avg(agg, (enum perf_counter_idx)i, rounds);
    }

    printf("%s\t%d\t%d\t%llu\t%.6f\t",
           kind,
           rounds,
           batch_rounds,
           (unsigned long long)agg->probe_total_ticks,
           (rounds > 0 && batch_rounds > 0)
               ? ((double)agg->probe_total_ticks / ((double)rounds * (double)batch_rounds))
               : -1.0);
    print_perf_table_values(&fake);
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    struct perf_session ps;
    struct perf_agg control_agg;
    struct perf_agg alias_agg;
    const size_t n = (size_t)bht_stub_count;
    size_t history_idx;
    size_t victim;
    size_t alias_idx;
    size_t control_idx;
    size_t alias_step = 4;
    uint64_t history_pattern = 0x2aaaaaull;
    int history_bits = 22;
    int rounds = 100;
    int batch_rounds = 32;
    int victim_prime_reps = 64;
    int attacker_prime_reps = 64;
    int attack_reps = 8;

    if (n < 64) {
        fprintf(stderr, "need at least 64 BHT stubs, got %zu\n", n);
        return 1;
    }

    victim = n / 3;
    if (argc > 1)
        alias_step = (size_t)strtoull(argv[1], NULL, 0);
    if (argc > 2)
        rounds = atoi(argv[2]);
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

    history_idx = choose_history_idx(victim, n);

    if (alias_step == 0 || rounds <= 0 || batch_rounds <= 0 ||
        victim_prime_reps <= 0 || attacker_prime_reps <= 0 || attack_reps <= 0 ||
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

    if (history_idx == victim || history_idx == alias_idx || history_idx == control_idx ||
        alias_idx == victim || control_idx == victim || alias_idx == control_idx) {
        fprintf(stderr, "failed to choose distinct history/victim/alias/control indices\n");
        return 1;
    }

    bht_try_pin_cpu0();
    bht_try_realtime();
    bht_try_nice();

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }
    if (perf_session_init(&ps) != 0) {
        fprintf(stderr, "perf_session_init failed\n");
        timer_close(&timer);
        return 1;
    }

    memset(&control_agg, 0, sizeof(control_agg));
    memset(&alias_agg, 0, sizeof(alias_agg));

    bht_warm_branch(history_idx);
    bht_warm_branch(victim);
    bht_warm_branch(alias_idx);
    bht_warm_branch(control_idx);

    printf("experiment=bht_predictor_perf_v1\n");
    printf("timer=%s\n", timer.name);
    printf("alias_step=%zu rounds=%d batch_rounds=%d victim_prime_reps=%d attacker_prime_reps=%d attack_reps=%d history_pattern=0x%llx history_bits=%d\n",
           alias_step,
           rounds,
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
    print_perf_support(&ps);
    printf("\n==== bht perf results ====\n");
    print_header();

    for (int round = 0; round < rounds; round++) {
        uint64_t ticks;

        if ((round & 1) == 0) {
            if (perf_session_begin(&ps) != 0)
                break;
            ticks = run_predictor_batch(&timer,
                                        history_idx,
                                        history_pattern,
                                        history_bits,
                                        victim,
                                        control_idx,
                                        victim_prime_reps,
                                        attacker_prime_reps,
                                        attack_reps,
                                        batch_rounds);
            if (perf_session_end(&ps) != 0)
                break;
            perf_agg_add(&control_agg, &ps, ticks);

            if (perf_session_begin(&ps) != 0)
                break;
            ticks = run_predictor_batch(&timer,
                                        history_idx,
                                        history_pattern,
                                        history_bits,
                                        victim,
                                        alias_idx,
                                        victim_prime_reps,
                                        attacker_prime_reps,
                                        attack_reps,
                                        batch_rounds);
            if (perf_session_end(&ps) != 0)
                break;
            perf_agg_add(&alias_agg, &ps, ticks);
        } else {
            if (perf_session_begin(&ps) != 0)
                break;
            ticks = run_predictor_batch(&timer,
                                        history_idx,
                                        history_pattern,
                                        history_bits,
                                        victim,
                                        alias_idx,
                                        victim_prime_reps,
                                        attacker_prime_reps,
                                        attack_reps,
                                        batch_rounds);
            if (perf_session_end(&ps) != 0)
                break;
            perf_agg_add(&alias_agg, &ps, ticks);

            if (perf_session_begin(&ps) != 0)
                break;
            ticks = run_predictor_batch(&timer,
                                        history_idx,
                                        history_pattern,
                                        history_bits,
                                        victim,
                                        control_idx,
                                        victim_prime_reps,
                                        attacker_prime_reps,
                                        attack_reps,
                                        batch_rounds);
            if (perf_session_end(&ps) != 0)
                break;
            perf_agg_add(&control_agg, &ps, ticks);
        }
    }

    print_row("control", &control_agg, rounds, batch_rounds);
    print_row("alias", &alias_agg, rounds, batch_rounds);
    printf("delta_probe_avg_ticks=%.6f\n",
           (double)alias_agg.probe_total_ticks / ((double)rounds * (double)batch_rounds) -
           (double)control_agg.probe_total_ticks / ((double)rounds * (double)batch_rounds));
    printf("delta_inst_branch_mispredict=%.3f\n",
           perf_agg_avg(&alias_agg, PERF_IDX_INST_BRANCH_MISPRED, rounds) -
           perf_agg_avg(&control_agg, PERF_IDX_INST_BRANCH_MISPRED, rounds));
    printf("delta_dir_mispredict=%.3f\n",
           perf_agg_avg(&alias_agg, PERF_IDX_DIR_MISPRED, rounds) -
           perf_agg_avg(&control_agg, PERF_IDX_DIR_MISPRED, rounds));
    printf("delta_branch_misses=%.3f\n",
           perf_agg_avg(&alias_agg, PERF_IDX_BRANCH_MISSES, rounds) -
           perf_agg_avg(&control_agg, PERF_IDX_BRANCH_MISSES, rounds));
    printf("delta_ifu_stall=%.3f\n",
           perf_agg_avg(&alias_agg, PERF_IDX_IFU_STALL, rounds) -
           perf_agg_avg(&control_agg, PERF_IDX_IFU_STALL, rounds));

    perf_session_close(&ps);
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
