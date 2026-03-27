#ifndef PAPER_PERF_HELPERS_H
#define PAPER_PERF_HELPERS_H

#include "paper_runtime_helpers.h"

#include <errno.h>
#include <linux/perf_event.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

/* perf 辅助层的职责：
 * 1) 给 generic hardware event 和 raw CPU PMU event 统一建模；
 * 2) 读出 /sys/bus/event_source/devices/cpu/type，给 raw event 选择正确的 PMU type；
 * 3) begin/end 时框定“只统计 workload 本体”的窄窗口；
 * 4) 根据 time_enabled/time_running 做 scaling，避免 perf multiplex 时原始 value 偏小。
 *
 * 因此这里不直接复用 timer backend 的 perf+mmap 路径：
 * timer backend 只是为 rdcycle/rdinstret 之类的热路径开门；
 * 而 IFU microbench 需要的是“一组可同时启停、可读 raw/generic 混合事件、可做 multiplex 修正”的计数接口。 */
enum perf_counter_idx {
    PERF_IDX_CYCLES = 0,
    PERF_IDX_INSTRUCTIONS,
    PERF_IDX_BRANCHES,
    PERF_IDX_BRANCH_MISSES,
    PERF_IDX_L1I_ACCESS,
    PERF_IDX_L1I_MISS,
    PERF_IDX_IFU_STALL,
    PERF_IDX_INST_BRANCH,
    PERF_IDX_INST_BRANCH_MISPRED,
    PERF_IDX_DIR_PRED,
    PERF_IDX_DIR_MISPRED,
    PERF_IDX_NR,
};

enum perf_event_kind {
    PERF_EVENT_HW = 0,
    PERF_EVENT_RAW_CPU,
};

struct perf_event_spec {
    const char *name;
    enum perf_event_kind kind;
    uint64_t config;
};

static const struct perf_event_spec k_perf_specs[PERF_IDX_NR] = {
    [PERF_IDX_CYCLES] = {
        .name = "cycles",
        .kind = PERF_EVENT_HW,
        .config = PERF_COUNT_HW_CPU_CYCLES,
    },
    [PERF_IDX_INSTRUCTIONS] = {
        .name = "instructions",
        .kind = PERF_EVENT_HW,
        .config = PERF_COUNT_HW_INSTRUCTIONS,
    },
    [PERF_IDX_BRANCHES] = {
        .name = "branches",
        .kind = PERF_EVENT_HW,
        .config = PERF_COUNT_HW_BRANCH_INSTRUCTIONS,
    },
    [PERF_IDX_BRANCH_MISSES] = {
        .name = "branch_misses",
        .kind = PERF_EVENT_HW,
        .config = PERF_COUNT_HW_BRANCH_MISSES,
    },
    [PERF_IDX_L1I_ACCESS] = {
        .name = "l1_icache_access",
        .kind = PERF_EVENT_RAW_CPU,
        .config = 0x1,
    },
    [PERF_IDX_L1I_MISS] = {
        .name = "l1_icache_miss",
        .kind = PERF_EVENT_RAW_CPU,
        .config = 0x2,
    },
    [PERF_IDX_IFU_STALL] = {
        .name = "ifu_stalled_cycle",
        .kind = PERF_EVENT_RAW_CPU,
        .config = 0x27,
    },
    [PERF_IDX_INST_BRANCH] = {
        .name = "inst_branch",
        .kind = PERF_EVENT_RAW_CPU,
        .config = 0x7,
    },
    [PERF_IDX_INST_BRANCH_MISPRED] = {
        .name = "inst_branch_mispredict",
        .kind = PERF_EVENT_RAW_CPU,
        .config = 0x6,
    },
    [PERF_IDX_DIR_PRED] = {
        .name = "branch_direction_prediction",
        .kind = PERF_EVENT_RAW_CPU,
        .config = 0x1c,
    },
    [PERF_IDX_DIR_MISPRED] = {
        .name = "branch_direction_misprediction",
        .kind = PERF_EVENT_RAW_CPU,
        .config = 0x1b,
    },
};

/* perf_counter_state 保存的是“单个事件在一次 begin/end 量测窗口后的最终状态”：
 * - fd / supported: 这个事件能否打开；
 * - value / time_enabled / time_running: perf read(fd) 原始返回的三元组；
 * - scaled_value: 按 multiplex 情况修正后的最终展示值。 */
struct perf_counter_state {
    int fd;
    int supported;
    uint64_t value;
    uint64_t time_enabled;
    uint64_t time_running;
    double scaled_value;
};

/* perf_session 是“一整批事件”的拥有者。
 * cpu_pmu_type 之所以要单独保存，是因为 raw event 不走 PERF_TYPE_HARDWARE，
 * 而是要用 /sys/bus/event_source/devices/cpu/type 暴露出来的 PMU 类型号。 */
struct perf_session {
    uint64_t cpu_pmu_type;
    struct perf_counter_state ctrs[PERF_IDX_NR];
};

/* 这个结构体并不和 perf_counter_state 重复：
 * - perf_read_value 是 read(fd) 的线性 ABI 布局；
 * - perf_counter_state 是程序内部保存/展示该事件状态的容器。 */
struct perf_read_value {
    uint64_t value;
    uint64_t time_enabled;
    uint64_t time_running;
};

static inline uint64_t read_cpu_pmu_type(void)
{
    return read_decimal_file_u64("/sys/bus/event_source/devices/cpu/type");
}

static inline int perf_open_one(struct perf_session *ps, enum perf_counter_idx idx)
{
    struct perf_event_attr attr;
    const struct perf_event_spec *spec = &k_perf_specs[idx];
    int type = PERF_TYPE_HARDWARE;
    int fd;

    if (!ps)
        return -1;

    if (spec->kind == PERF_EVENT_RAW_CPU) {
        if (ps->cpu_pmu_type == 0)
            return 0;
        type = (int)ps->cpu_pmu_type;
    }

    memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = (uint32_t)type;
    attr.config = spec->config;
    attr.disabled = 1;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;
    attr.exclude_idle = 1;
    attr.read_format = PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;

    fd = (int)syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0);
    if (fd < 0) {
        fprintf(stderr,
                "warn: perf_event_open(%s) failed: %s\n",
                spec->name,
                strerror(errno));
        return 0;
    }

    ps->ctrs[idx].fd = fd;
    ps->ctrs[idx].supported = 1;
    return 0;
}

static inline int perf_session_init(struct perf_session *ps)
{
    size_t supported = 0;

    if (!ps)
        return -1;

    memset(ps, 0, sizeof(*ps));
    ps->cpu_pmu_type = read_cpu_pmu_type();
    for (size_t i = 0; i < PERF_IDX_NR; i++)
        ps->ctrs[i].fd = -1;

    for (size_t i = 0; i < PERF_IDX_NR; i++) {
        if (perf_open_one(ps, (enum perf_counter_idx)i) != 0)
            return -1;
        if (ps->ctrs[i].supported)
            supported++;
    }

    if (supported == 0) {
        fprintf(stderr, "no perf events available\n");
        return -1;
    }

    return 0;
}

static inline void perf_session_close(struct perf_session *ps)
{
    if (!ps)
        return;

    for (size_t i = 0; i < PERF_IDX_NR; i++) {
        if (ps->ctrs[i].fd >= 0) {
            close(ps->ctrs[i].fd);
            ps->ctrs[i].fd = -1;
        }
        ps->ctrs[i].supported = 0;
    }
}

/* begin/end 这一对函数的作用就是把统计窗口精确夹在 workload 两侧：
 * begin: reset + enable 所有已支持事件；
 * end  : disable + read 三元组，并立即算出 scaled_value。 */
static inline int perf_session_begin(struct perf_session *ps)
{
    if (!ps)
        return -1;

    for (size_t i = 0; i < PERF_IDX_NR; i++) {
        struct perf_counter_state *ctr = &ps->ctrs[i];

        if (!ctr->supported || ctr->fd < 0)
            continue;
        ctr->value = 0;
        ctr->time_enabled = 0;
        ctr->time_running = 0;
        ctr->scaled_value = 0.0;
        if (ioctl(ctr->fd, PERF_EVENT_IOC_RESET, 0) != 0)
            return -1;
        if (ioctl(ctr->fd, PERF_EVENT_IOC_ENABLE, 0) != 0)
            return -1;
    }

    return 0;
}

static inline int perf_session_end(struct perf_session *ps)
{
    if (!ps)
        return -1;

    for (size_t i = 0; i < PERF_IDX_NR; i++) {
        struct perf_counter_state *ctr = &ps->ctrs[i];
        struct perf_read_value rv;
        ssize_t nr;

        if (!ctr->supported || ctr->fd < 0)
            continue;
        if (ioctl(ctr->fd, PERF_EVENT_IOC_DISABLE, 0) != 0)
            return -1;
        nr = read(ctr->fd, &rv, sizeof(rv));
        if (nr != (ssize_t)sizeof(rv))
            return -1;

        ctr->value = rv.value;
        ctr->time_enabled = rv.time_enabled;
        ctr->time_running = rv.time_running;
        if (rv.time_running == 0 || rv.time_enabled == 0 ||
            rv.time_running == rv.time_enabled) {
            ctr->scaled_value = (double)rv.value;
        } else {
            ctr->scaled_value = (double)rv.value *
                                (double)rv.time_enabled /
                                (double)rv.time_running;
        }
    }

    return 0;
}

/* 默认返回 scaled_value，是因为 microbench 想比较的是“估计真实发生了多少次事件”；
 * 若 perf 因硬件计数器数量不足而 multiplex，直接返回 raw value 会系统性低估。 */
static inline double perf_value(const struct perf_session *ps, enum perf_counter_idx idx)
{
    if (!ps || idx >= PERF_IDX_NR)
        return -1.0;
    if (!ps->ctrs[idx].supported)
        return -1.0;
    return ps->ctrs[idx].scaled_value;
}

/* ratio_or_neg1 只是把输出表里的派生指标统一成一个小 helper；
 * 分母缺失或 <=0 时返回 -1 作为“当前无有效比值”。 */
static inline double ratio_or_neg1(double num, double den)
{
    if (num < 0.0 || den <= 0.0)
        return -1.0;
    return num / den;
}

static inline void print_perf_support(const struct perf_session *ps)
{
    print_section("perf support");
    print_kv_u64("cpu_pmu_type", ps->cpu_pmu_type);
    for (size_t i = 0; i < PERF_IDX_NR; i++) {
        printf("  %-28s\t: %s\n",
               k_perf_specs[i].name,
               ps->ctrs[i].supported ? "yes" : "no");
    }
}

static inline void print_perf_table_header(void)
{
    printf("cycles\tinstructions\tbranches\tbranch_misses"
           "\tl1_icache_access\tl1_icache_miss\tifu_stalled_cycle"
           "\tinst_branch\tinst_branch_mispredict"
           "\tbranch_direction_prediction\tbranch_direction_misprediction"
           "\tipc\tbranch_miss_rate\tl1i_miss_rate"
           "\tinst_branch_mispredict_rate\tdir_misp_rate\tifu_stall_per_kinst\n");
}

static inline void print_perf_table_values(const struct perf_session *ps)
{
    const double cycles = perf_value(ps, PERF_IDX_CYCLES);
    const double inst = perf_value(ps, PERF_IDX_INSTRUCTIONS);
    const double branches = perf_value(ps, PERF_IDX_BRANCHES);
    const double branch_misses = perf_value(ps, PERF_IDX_BRANCH_MISSES);
    const double l1i_access = perf_value(ps, PERF_IDX_L1I_ACCESS);
    const double l1i_miss = perf_value(ps, PERF_IDX_L1I_MISS);
    const double ifu_stall = perf_value(ps, PERF_IDX_IFU_STALL);
    const double inst_branch = perf_value(ps, PERF_IDX_INST_BRANCH);
    const double inst_branch_mispred = perf_value(ps, PERF_IDX_INST_BRANCH_MISPRED);
    const double dir_pred = perf_value(ps, PERF_IDX_DIR_PRED);
    const double dir_mispred = perf_value(ps, PERF_IDX_DIR_MISPRED);
    const double ipc = ratio_or_neg1(inst, cycles);
    const double branch_miss_rate = ratio_or_neg1(branch_misses, branches);
    const double l1i_miss_rate = ratio_or_neg1(l1i_miss, l1i_access);
    const double inst_branch_mispred_rate = ratio_or_neg1(inst_branch_mispred, inst_branch);
    const double dir_misp_rate = ratio_or_neg1(dir_mispred, dir_pred);
    const double ifu_stall_per_kinst = (ifu_stall >= 0.0 && inst > 0.0)
                                           ? (ifu_stall * 1000.0 / inst)
                                           : -1.0;

    printf("%.3f\t%.3f\t%.3f\t%.3f"
           "\t%.3f\t%.3f\t%.3f"
           "\t%.3f\t%.3f"
           "\t%.3f\t%.3f"
           "\t%.6f\t%.6f\t%.6f"
           "\t%.6f\t%.6f\t%.6f\n",
           cycles,
           inst,
           branches,
           branch_misses,
           l1i_access,
           l1i_miss,
           ifu_stall,
           inst_branch,
           inst_branch_mispred,
           dir_pred,
           dir_mispred,
           ipc,
           branch_miss_rate,
           l1i_miss_rate,
           inst_branch_mispred_rate,
           dir_misp_rate,
           ifu_stall_per_kinst);
}

#endif
