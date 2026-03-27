#ifndef C910_PAPER_BHT_COMMON_H
#define C910_PAPER_BHT_COMMON_H

#define _GNU_SOURCE

#include "timer_backend.h"

#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>

typedef uint64_t (*bht_stub_fn)(uint64_t, uint64_t);

extern const uint64_t bht_stub_count;
extern bht_stub_fn bht_stub_table[];
extern const unsigned char bht_branch_offset_table[];

static volatile uint64_t g_bht_sink;

struct bht_tick_summary {
    uint64_t min;
    uint64_t max;
    uint64_t p50;
    uint64_t p90;
    uint64_t p95;
    double mean;
};

static inline void bht_try_pin_cpu0(void)
{
    cpu_set_t set;

    CPU_ZERO(&set);
    CPU_SET(0, &set);
    (void)sched_setaffinity(0, sizeof(set), &set);
}

static inline void bht_try_realtime(void)
{
    struct sched_param sp;

    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 80;
    (void)sched_setscheduler(0, SCHED_FIFO, &sp);
}

static inline void bht_try_nice(void)
{
    (void)setpriority(PRIO_PROCESS, 0, -20);
}

static inline uint64_t bht_call_stub_once(size_t idx, uint64_t x, uint64_t flag)
{
    return bht_stub_table[idx](x, flag);
}

static inline void bht_run_history_pattern(size_t history_idx, uint64_t pattern, int bits)
{
    uint64_t x = 1;

    for (int bit = bits - 1; bit >= 0; bit--)
        x = bht_call_stub_once(history_idx, x, (pattern >> bit) & 1u);
    g_bht_sink += x;
}

static inline void bht_train_branch(size_t history_idx,
                                    uint64_t pattern,
                                    int bits,
                                    size_t branch_idx,
                                    uint64_t outcome,
                                    int reps)
{
    uint64_t x = 1;

    for (int i = 0; i < reps; i++) {
        bht_run_history_pattern(history_idx, pattern, bits);
        x = bht_call_stub_once(branch_idx, x, outcome);
    }
    g_bht_sink += x;
}

static inline uint64_t bht_probe_branch(const struct timer_ctx *timer,
                                        size_t history_idx,
                                        uint64_t pattern,
                                        int bits,
                                        size_t branch_idx,
                                        uint64_t outcome)
{
    uint64_t x = 1;
    uint64_t t0;

    bht_run_history_pattern(history_idx, pattern, bits);
    t0 = timer_read(timer);
    x = bht_call_stub_once(branch_idx, x, outcome);
    g_bht_sink += x;
    return timer_read(timer) - t0;
}

static inline void bht_warm_branch(size_t idx)
{
    uint64_t x = 1;

    for (int i = 0; i < 8; i++) {
        x = bht_call_stub_once(idx, x, 1);
        x = bht_call_stub_once(idx, x, 0);
    }
    g_bht_sink += x;
}

static inline uintptr_t bht_stub_addr(size_t idx)
{
    return (uintptr_t)bht_stub_table[idx];
}

static inline uintptr_t bht_branch_pc(size_t idx)
{
    return (uintptr_t)bht_stub_table[idx] + (uintptr_t)bht_branch_offset_table[idx];
}

static inline unsigned bht_branch_offset_bytes(size_t idx)
{
    return (unsigned)bht_branch_offset_table[idx];
}

static inline unsigned bht_selector_row(size_t idx)
{
    return (unsigned)((bht_branch_pc(idx) >> 6) & 0x7fu);
}

static inline unsigned bht_selector_slot(size_t idx)
{
    return (unsigned)((bht_branch_pc(idx) >> 3) & 0x7u);
}

static inline unsigned bht_pcindex10(size_t idx)
{
    return (unsigned)((bht_branch_pc(idx) >> 3) & 0x3ffu);
}

static inline unsigned bht_pred_pc_low(size_t idx)
{
    return (unsigned)((bht_branch_pc(idx) >> 3) & 0xfu);
}

static inline int bht_same_selector_entry(size_t a, size_t b)
{
    return bht_selector_row(a) == bht_selector_row(b) &&
           bht_selector_slot(a) == bht_selector_slot(b);
}

static inline int bht_same_pred_pc_low(size_t a, size_t b)
{
    return bht_pred_pc_low(a) == bht_pred_pc_low(b);
}

static inline size_t bht_find_step_index(size_t victim, size_t step, size_t n)
{
    if (victim + step < n)
        return victim + step;
    if (victim >= step)
        return victim - step;
    return (victim + 1) % n;
}

static inline void bht_print_stub_desc(const char *label, size_t idx)
{
    printf("%-10s idx=%4zu stub=0x%016llx branch_pc=0x%016llx br_off=%2u "
           "sel_row=%3u sel_slot=%u pcindex10=0x%03x pc_low_6_3=0x%x\n",
           label,
           idx,
           (unsigned long long)bht_stub_addr(idx),
           (unsigned long long)bht_branch_pc(idx),
           bht_branch_offset_bytes(idx),
           bht_selector_row(idx),
           bht_selector_slot(idx),
           bht_pcindex10(idx),
           bht_pred_pc_low(idx));
}

static inline int bht_u64_cmp(const void *lhs, const void *rhs)
{
    const uint64_t a = *(const uint64_t *)lhs;
    const uint64_t b = *(const uint64_t *)rhs;

    return (a > b) - (a < b);
}

static inline void bht_summarize_ticks(const uint64_t *samples,
                                       int sample_count,
                                       struct bht_tick_summary *out)
{
    uint64_t *tmp;
    double total = 0.0;

    memset(out, 0, sizeof(*out));
    if (!samples || sample_count <= 0)
        return;

    tmp = (uint64_t *)malloc((size_t)sample_count * sizeof(uint64_t));
    if (!tmp) {
        for (int i = 0; i < sample_count; i++)
            total += (double)samples[i];
        out->mean = total / (double)sample_count;
        return;
    }

    for (int i = 0; i < sample_count; i++) {
        tmp[i] = samples[i];
        total += (double)samples[i];
    }
    qsort(tmp, (size_t)sample_count, sizeof(uint64_t), bht_u64_cmp);

    out->min = tmp[0];
    out->max = tmp[sample_count - 1];
    out->p50 = tmp[sample_count / 2];
    out->p90 = tmp[(sample_count * 90) / 100];
    out->p95 = tmp[(sample_count * 95) / 100];
    out->mean = total / (double)sample_count;
    free(tmp);
}

static inline void bht_print_summary_row(const char *label,
                                         const struct bht_tick_summary *s)
{
    printf("%-10s mean=%9.3f p50=%4llu p90=%4llu p95=%4llu min=%4llu max=%4llu\n",
           label,
           s->mean,
           (unsigned long long)s->p50,
           (unsigned long long)s->p90,
           (unsigned long long)s->p95,
           (unsigned long long)s->min,
           (unsigned long long)s->max);
}

#endif
