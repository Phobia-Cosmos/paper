#define _GNU_SOURCE
#include "timer_backend.h"

#include <errno.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifdef __riscv

#include "../../paper_perf_helpers.h"

/*
 * 说明：
 * - 非主逻辑的进程调度、基础输出、互素步长选择、PRNG，以及 perf 事件描述/会话管理，
 *   现在都收敛到了 paper 根目录下的共享头文件：
 *     - paper_runtime_helpers.h
 *     - paper_perf_helpers.h
 * - 本文件尽量只保留 IFU / BTB / BHT / icache 微基准本身的工作负载与命令逻辑。
 */
typedef uint64_t (*btb_stub_fn)(uint64_t);
typedef uint64_t (*bht_stub_fn)(uint64_t, uint64_t);

extern const uint64_t btb_stub_count;
extern btb_stub_fn btb_stub_table[];
extern const uint64_t bht_stub_count;
extern bht_stub_fn bht_stub_table[];

static volatile uint64_t g_sink;

/* BHT pattern 语义：
 * - ALWAYS_T / ALWAYS_NT：每次都给同一种方向；
 * - ALT：taken / not-taken 交替；
 * - RANDOM：按固定 seed 驱动的伪随机序列；
 * - ALL：命令行元选项，表示一次把四种 concrete pattern 都跑一遍，
 *        它本身不是某个会直接喂给 BHT stub 的运行时 flag。 */
enum bht_pattern {
    BHT_PATTERN_ALWAYS_T = 0,
    BHT_PATTERN_ALWAYS_NT,
    BHT_PATTERN_ALT,
    BHT_PATTERN_RANDOM,
    BHT_PATTERN_ALL,
};

struct measure_result {
    uint64_t elapsed_ticks;
};

static const uint64_t k_bht_default_seed = 0x123456789abcdef0ull;
static const int k_btb_warm_reps = 4;

static inline uint64_t call_btb_once(size_t idx, uint64_t x)
{
    return btb_stub_table[idx](x);
}

static inline uint64_t call_bht_once(size_t idx, uint64_t x, uint64_t flag)
{
    return bht_stub_table[idx](x, flag);
}

/* 计时器优先选 rdcycle：这是当前板上分辨率最高、与既有实验最一致的后端；
 * 若 rdcycle 路径不可用，再退回 timer backend 的自动选择。 */
static int init_fast_timer(struct timer_ctx *timer)
{
    if (timer_init_preferred(timer, TIMER_RDCYCLE) == 0)
        return 0;
    return timer_init(timer);
}

/* perf 事件描述、open/init/begin/end、scaling 逻辑都已经封装到 paper_perf_helpers.h。
 * 这里保留的 run_timed_only / run_perf_only 只是两层很薄的执行器：
 * - run_timed_only: 用 timer backend 框住 workload，得到 wall-clock / rdcycle 类延迟；
 * - run_perf_only : 用 perf begin/end 框住 workload，得到 PMU 计数。 */
static int run_timed_only(const struct timer_ctx *timer,
                          void (*workload)(void *),
                          void *workload_arg,
                          struct measure_result *out)
{
    uint64_t t0;
    uint64_t t1;

    if (!timer || !workload || !out)
        return -1;

    t0 = timer_read(timer);
    workload(workload_arg);
    t1 = timer_read(timer);
    out->elapsed_ticks = t1 - t0;
    return 0;
}

static int run_perf_only(struct perf_session *ps,
                         void (*workload)(void *),
                         void *workload_arg)
{
    if (!ps || !workload)
        return -1;

    if (perf_session_begin(ps) != 0)
        return -1;
    workload(workload_arg);
    if (perf_session_end(ps) != 0)
        return -1;
    return 0;
}

struct icache_workload {
    size_t footprint;
    size_t step;
    uint64_t total_calls;
};

/* icache_workload 描述一段“按某个 footprint 循环扫 BTB stub 代码体”的工作负载：
 * - footprint : 本轮工作集里包含多少个不同 stub；
 * - step      : 每次前进多少个 stub；取与 footprint 互素，保证遍历完整个工作集；
 * - total_calls: 总共做多少次间接调用。 */
/* 通过 step 在 footprint 个 BTB stub 上循环跳转，
 * 形成一段可控的取指工作集，用来观察前端/I-cache 压力。 */
static void run_icache_workload(void *opaque)
{
    struct icache_workload *wl = (struct icache_workload *)opaque;
    uint64_t x = 1;
    size_t idx = 0;

    for (uint64_t i = 0; i < wl->total_calls; i++) {
        idx += wl->step;
        if (idx >= wl->footprint)
            idx -= wl->footprint;
        x = call_btb_once(idx, x);
    }

    g_sink += x;
}

/* 预热同一组 code footprint，先把首次取指/BTB 建立等冷启动噪声压下去，
 * 再进入真正计时或 perf 计数窗口。 */
static void warm_icache_footprint(size_t footprint, uint64_t warm_calls)
{
    struct icache_workload wl;

    wl.footprint = footprint;
    wl.step = choose_coprime_step(footprint);
    wl.total_calls = warm_calls;
    run_icache_workload(&wl);
}

static enum bht_pattern parse_bht_pattern(const char *s)
{
    if (!s)
        return BHT_PATTERN_ALL;
    if (!strcasecmp(s, "always_t") || !strcasecmp(s, "t") || !strcasecmp(s, "taken"))
        return BHT_PATTERN_ALWAYS_T;
    if (!strcasecmp(s, "always_nt") || !strcasecmp(s, "nt") || !strcasecmp(s, "not_taken"))
        return BHT_PATTERN_ALWAYS_NT;
    if (!strcasecmp(s, "alt") || !strcasecmp(s, "alternate"))
        return BHT_PATTERN_ALT;
    if (!strcasecmp(s, "random") || !strcasecmp(s, "rand"))
        return BHT_PATTERN_RANDOM;
    if (!strcasecmp(s, "all"))
        return BHT_PATTERN_ALL;

    fprintf(stderr, "unknown bht pattern: %s\n", s);
    exit(1);
}

static const char *bht_pattern_name(enum bht_pattern p)
{
    switch (p) {
    case BHT_PATTERN_ALWAYS_T:
        return "always_t";
    case BHT_PATTERN_ALWAYS_NT:
        return "always_nt";
    case BHT_PATTERN_ALT:
        return "alt";
    case BHT_PATTERN_RANDOM:
        return "random";
    case BHT_PATTERN_ALL:
        return "all";
    }
    return "unknown";
}

/* bht_workload 描述 BHT 压测序列：
 * - pattern    : 本轮使用的方向模式；
 * - footprint  : 轮转访问多少个不同 BHT stub；
 * - step       : 与 footprint 互素的轮转步长；
 * - total_calls: 总调用次数；
 * - seed       : RANDOM 模式的确定性伪随机初始状态；
 * - taken_calls / nt_calls: 本轮实际生成的 taken / not-taken 次数统计。 */
struct bht_workload {
    enum bht_pattern pattern;
    size_t footprint;
    size_t step;
    uint64_t total_calls;
    uint64_t seed;
    uint64_t taken_calls;
    uint64_t nt_calls;
};

/* flag 语义固定为 0=taken, 1=not-taken。
 * BHT_PATTERN_ALL 不是运行时 flag，而是“把所有 concrete pattern 都跑一遍”的 CLI 元选项；
 * 真正进入本函数时，调用者会把它拆成 always_t/always_nt/alt/random。 */
static uint64_t bht_flag_for_iter(enum bht_pattern pattern, uint64_t iter, uint64_t *state)
{
    switch (pattern) {
    case BHT_PATTERN_ALWAYS_T:
        return 0;
    case BHT_PATTERN_ALWAYS_NT:
        return 1;
    case BHT_PATTERN_ALT:
        return (iter & 1u) ? 1u : 0u;
    case BHT_PATTERN_RANDOM:
        return xorshift64(state) & 1u;
    case BHT_PATTERN_ALL:
        break;
    }
    return 1;
}

/* BHT 压测逻辑：
 * 1) 选出本轮 flag（0=taken, 1=not-taken）；
 * 2) 按 step 在 footprint 个 BHT stub 之间轮转；
 * 3) 把 flag 传给对应 stub，统计 taken/nt 次数；
 * 4) 最终通过累计调用去观察不同方向模式对前端/预测器计数的影响。 */
static void run_bht_workload(void *opaque)
{
    struct bht_workload *wl = (struct bht_workload *)opaque;
    uint64_t x = 1;
    /* RANDOM 模式不用时间戳起种子，而是固定 seed，
     * 这样每次实验都能复现同一条伪随机方向序列，便于横向比较。 */
    uint64_t state = wl->seed;
    size_t idx = 0;

    wl->taken_calls = 0;
    wl->nt_calls = 0;

    for (uint64_t i = 0; i < wl->total_calls; i++) {
        const uint64_t flag = bht_flag_for_iter(wl->pattern, i, &state);

        idx += wl->step;
        if (idx >= wl->footprint)
            idx -= wl->footprint;

        if (flag == 0)
            wl->taken_calls++;
        else
            wl->nt_calls++;
        x = call_bht_once(idx, x, flag);
    }

    g_sink += x;
}

static int idx_in_list(const size_t *idxs, size_t count, size_t idx)
{
    for (size_t i = 0; i < count; i++) {
        if (idxs[i] == idx)
            return 1;
    }
    return 0;
}

static void run_btb_reps(size_t idx, int reps)
{
    uint64_t x = 1;

    for (int i = 0; i < reps; i++)
        x = call_btb_once(idx, x);
    g_sink += x;
}

/* run_btb_index_list 按调用者给定的 reps 真正执行一轮 BTB 训练/攻击；
 * warm_btb_indices 则只做固定的小剂量预热，让 victim/attacker 先进入相近初态，
 * 避免把“第一次触发 stub”本身的冷启动差异带进正式统计。 */
static void run_btb_index_list(const size_t *idxs, size_t count, int reps)
{
    for (size_t i = 0; i < count; i++)
        run_btb_reps(idxs[i], reps);
}

static void warm_btb_indices(const size_t *idxs, size_t count)
{
    for (size_t i = 0; i < count; i++)
        run_btb_reps(idxs[i], k_btb_warm_reps);
}

/* 这里把 BTB 候选分成两类：
 * - row9_only: stub 间距取 64 个 stub，即地址差 64 * 64B = 4096 = 2^12。
 *   这样 PC[11:3]（9 bit）保持不变，但 PC[12:3]（10 bit）会在更高一位上变化，
 *   用来测试“只撞到 9-bit slice”是否已经足够。
 * - idx10    : stub 间距取 128 个 stub，即地址差 128 * 64B = 8192 = 2^13。
 *   这样 PC[12:3] 整个 10-bit slice 都保持一致，更像“完整同 index”候选。
 * 代码里之所以直接写 64/128，就是把“每个 stub 64B 对齐”这个事实代入了地址公式。 */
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

/* 这四个函数分成“带 timer 的 probe 延迟统计”和“只跑 workload、不插 timer 的 perf 计数”两条路径：
 * - run_probe_episode_batch   : 单个 sample 内做 self-train + attacker + timed probe，累加 probe 延迟；
 * - run_btb_perf_workload     : 把上面的 timed probe episode 重复很多次，得到总 probe 延迟；
 * - run_probe_episode_count_only: 与前者训练/攻击序列相同，但不插 timer_read，避免污染 perf 事件；
 * - run_btb_count_workload    : 重复 count-only episode，专供 perf begin/end 包围。 */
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

        run_btb_reps(victim, self_train_reps);
        run_btb_index_list(attackers, attacker_count, attacker_reps);
        t0 = timer_read(timer);
        x = call_btb_once(victim, x);
        total += timer_read(timer) - t0;
    }

    g_sink += x;
    return total;
}

struct btb_perf_workload {
    const struct timer_ctx *timer;
    size_t victim;
    const size_t *attackers;
    size_t attacker_count;
    int samples;
    int batch_rounds;
    int self_train_reps;
    int attacker_reps;
    uint64_t probe_total;
};

static void run_btb_perf_workload(void *opaque)
{
    struct btb_perf_workload *wl = (struct btb_perf_workload *)opaque;

    wl->probe_total = 0;
    for (int s = 0; s < wl->samples; s++) {
        wl->probe_total += run_probe_episode_batch(wl->timer,
                                                   wl->victim,
                                                   wl->attackers,
                                                   wl->attacker_count,
                                                   wl->self_train_reps,
                                                   wl->attacker_reps,
                                                   wl->batch_rounds);
    }
}

static void run_probe_episode_count_only(size_t victim,
                                         const size_t *attackers,
                                         size_t attacker_count,
                                         int self_train_reps,
                                         int attacker_reps,
                                         int batch_rounds)
{
    uint64_t x = 1;

    for (int r = 0; r < batch_rounds; r++) {
        run_btb_reps(victim, self_train_reps);
        run_btb_index_list(attackers, attacker_count, attacker_reps);
        x = call_btb_once(victim, x);
    }

    g_sink += x;
}

struct btb_count_workload {
    size_t victim;
    const size_t *attackers;
    size_t attacker_count;
    int samples;
    int batch_rounds;
    int self_train_reps;
    int attacker_reps;
};

static void run_btb_count_workload(void *opaque)
{
    struct btb_count_workload *wl = (struct btb_count_workload *)opaque;

    for (int s = 0; s < wl->samples; s++) {
        run_probe_episode_count_only(wl->victim,
                                     wl->attackers,
                                     wl->attacker_count,
                                     wl->self_train_reps,
                                     wl->attacker_reps,
                                     wl->batch_rounds);
    }
}


enum btb_family_kind {
    BTB_FAMILY_ROW9_ONLY = 0,
    BTB_FAMILY_IDX10,
};

struct btb_refine_item {
    size_t raw_pos;
    size_t cand;
    size_t ctrl;
    intptr_t delta_stub;
    double attack_avg;
    double control_avg;
    double delta;
};

static enum btb_family_kind parse_btb_family(const char *s)
{
    if (!s || !strcasecmp(s, "idx10") || !strcasecmp(s, "10") || !strcasecmp(s, "index10"))
        return BTB_FAMILY_IDX10;
    if (!strcasecmp(s, "row9") || !strcasecmp(s, "row9_only") ||
        !strcasecmp(s, "9") || !strcasecmp(s, "row"))
        return BTB_FAMILY_ROW9_ONLY;

    fprintf(stderr, "unknown btb family: %s\n", s);
    exit(1);
}

static const char *btb_family_name(enum btb_family_kind family)
{
    return (family == BTB_FAMILY_IDX10) ? "idx10" : "row9_only";
}

static int cmp_btb_refine_item_desc(const void *lhs, const void *rhs)
{
    const struct btb_refine_item *a = (const struct btb_refine_item *)lhs;
    const struct btb_refine_item *b = (const struct btb_refine_item *)rhs;

    if (a->delta < b->delta)
        return 1;
    if (a->delta > b->delta)
        return -1;
    if (a->raw_pos > b->raw_pos)
        return 1;
    if (a->raw_pos < b->raw_pos)
        return -1;
    return 0;
}

static int choose_nearby_control(size_t victim,
                                 size_t cand,
                                 size_t n,
                                 const size_t *blocked,
                                 size_t blocked_count,
                                 size_t *out)
{
    static const int shifts[] = {
        1, -1, 2, -2, 3, -3, 4, -4,
        5, -5, 6, -6, 7, -7, 8, -8,
        9, -9, 10, -10, 11, -11, 12, -12,
        13, -13, 14, -14, 15, -15, 16, -16,
    };

    if (!out)
        return -1;

    for (size_t i = 0; i < sizeof(shifts) / sizeof(shifts[0]); i++) {
        const intptr_t probe = (intptr_t)cand + (intptr_t)shifts[i];
        size_t idx;

        if (probe < 0 || probe >= (intptr_t)n)
            continue;
        idx = (size_t)probe;
        if (idx == victim)
            continue;
        if ((idx % 64) == (victim % 64))
            continue;
        if (idx_in_list(blocked, blocked_count, idx))
            continue;
        *out = idx;
        return 0;
    }

    for (size_t idx = 0; idx < n; idx++) {
        if (idx == victim)
            continue;
        if ((idx % 64) == (victim % 64))
            continue;
        if (idx_in_list(blocked, blocked_count, idx))
            continue;
        *out = idx;
        return 0;
    }

    return -1;
}

static double measure_probe_avg_for_attackers(const struct timer_ctx *timer,
                                              size_t victim,
                                              const size_t *attackers,
                                              size_t attacker_count,
                                              int samples,
                                              int batch_rounds,
                                              int self_train_reps,
                                              int attacker_reps)
{
    const size_t victim_only[1] = {victim};
    uint64_t total = 0;

    warm_btb_indices(victim_only, 1);
    if (attackers && attacker_count > 0)
        warm_btb_indices(attackers, attacker_count);

    for (int s = 0; s < samples; s++) {
        total += run_probe_episode_batch(timer,
                                         victim,
                                         attackers,
                                         attacker_count,
                                         self_train_reps,
                                         attacker_reps,
                                         batch_rounds);
    }

    return (double)total / (double)samples;
}

static int cmd_btb_refine(int argc,
                          char **argv,
                          const struct timer_ctx *timer)
{
    const size_t n = (size_t)btb_stub_count;
    size_t victim = n / 3;
    enum btb_family_kind family = BTB_FAMILY_IDX10;
    size_t pool_limit = 10;
    int samples = 400;
    int batch_rounds = 16;
    int self_train_reps = 1024;
    int attacker_reps = 64;
    const size_t pool_alloc = 64;
    size_t *row9_list;
    size_t *idx10_list;
    size_t *control_list;
    size_t *matched_ctrl;
    struct btb_refine_item *items;
    size_t row9_count;
    size_t idx10_count;
    size_t control_count;
    size_t *raw_list;
    size_t raw_count;

    if (argc > 2)
        victim = (size_t)strtoull(argv[2], NULL, 0) % n;
    if (argc > 3)
        family = parse_btb_family(argv[3]);
    if (argc > 4)
        pool_limit = (size_t)strtoull(argv[4], NULL, 0);
    if (argc > 5)
        samples = atoi(argv[5]);
    if (argc > 6)
        batch_rounds = atoi(argv[6]);
    if (argc > 7)
        self_train_reps = atoi(argv[7]);
    if (argc > 8)
        attacker_reps = atoi(argv[8]);

    if (n < 1024 || pool_limit == 0 || samples <= 0 || batch_rounds <= 0 ||
        self_train_reps <= 0 || attacker_reps <= 0) {
        fprintf(stderr, "btb_refine: invalid args or not enough stubs (n=%zu)\n", n);
        return 1;
    }

    row9_list = (size_t *)calloc(pool_alloc, sizeof(*row9_list));
    idx10_list = (size_t *)calloc(pool_alloc, sizeof(*idx10_list));
    control_list = (size_t *)calloc(pool_alloc, sizeof(*control_list));
    matched_ctrl = (size_t *)calloc(pool_alloc, sizeof(*matched_ctrl));
    items = (struct btb_refine_item *)calloc(pool_alloc, sizeof(*items));
    if (!row9_list || !idx10_list || !control_list || !matched_ctrl || !items) {
        fprintf(stderr, "btb_refine: oom\n");
        free(row9_list);
        free(idx10_list);
        free(control_list);
        free(matched_ctrl);
        free(items);
        return 1;
    }

    row9_count = build_row9_only_list(victim, n, pool_alloc, row9_list);
    idx10_count = build_idx10_list(victim, n, pool_alloc, idx10_list);
    {
        size_t *blocked = (size_t *)calloc(1 + row9_count + idx10_count + pool_alloc, sizeof(*blocked));
        size_t pos = 0;

        if (!blocked) {
            fprintf(stderr, "btb_refine: oom\n");
            free(row9_list);
            free(idx10_list);
            free(control_list);
            free(matched_ctrl);
            free(items);
            return 1;
        }

        blocked[pos++] = victim;
        for (size_t i = 0; i < row9_count; i++)
            blocked[pos++] = row9_list[i];
        for (size_t i = 0; i < idx10_count; i++)
            blocked[pos++] = idx10_list[i];
        control_count = build_control_list(victim, n, blocked, pos, pool_alloc, control_list);

        raw_list = (family == BTB_FAMILY_IDX10) ? idx10_list : row9_list;
        raw_count = (family == BTB_FAMILY_IDX10) ? idx10_count : row9_count;
        if (pool_limit > raw_count)
            pool_limit = raw_count;

        for (size_t i = 0; i < pool_limit; i++) {
            if (choose_nearby_control(victim, raw_list[i], n, blocked, pos, &matched_ctrl[i]) != 0) {
                fprintf(stderr, "btb_refine: failed to choose matched control for candidate %zu\n", i);
                free(blocked);
                free(row9_list);
                free(idx10_list);
                free(control_list);
                free(matched_ctrl);
                free(items);
                return 1;
            }
            blocked[pos++] = matched_ctrl[i];
        }

        free(blocked);
    }

    print_section("run config");
    print_kv_str("mode", "btb_refine");
    print_kv_str("timer_backend", timer->name);
    print_kv_u64("btb_stub_count", n);
    print_kv_u64("victim_idx", victim);
    print_kv_hex("victim_addr", (uint64_t)(uintptr_t)btb_stub_table[victim]);
    print_kv_hex("victim_pc_12_3", (uint64_t)(((uintptr_t)btb_stub_table[victim] >> 3) & 0x3ffull));
    print_kv_hex("victim_pc_11_3", (uint64_t)(((uintptr_t)btb_stub_table[victim] >> 3) & 0x1ffull));
    print_kv_str("family", btb_family_name(family));
    print_kv_u64("pool_limit", pool_limit);
    print_kv_u64("samples", (uint64_t)samples);
    print_kv_u64("batch_rounds", (uint64_t)batch_rounds);
    print_kv_u64("self_train_reps", (uint64_t)self_train_reps);
    print_kv_u64("attacker_reps", (uint64_t)attacker_reps);
    print_kv_u64("row9_candidates", row9_count);
    print_kv_u64("idx10_candidates", idx10_count);
    print_kv_u64("control_candidates", control_count);

    print_section("raw candidate pool");
    printf("raw_pos\tcand_idx\tdelta_stub\tdelta_bytes\tcand_pc_12_3\tcand_pc_11_3\tmatched_ctrl\tctrl_delta_stub\tctrl_pc_12_3\tctrl_pc_11_3\n");
    for (size_t i = 0; i < pool_limit; i++) {
        const intptr_t cand_delta = (intptr_t)raw_list[i] - (intptr_t)victim;
        const intptr_t ctrl_delta = (intptr_t)matched_ctrl[i] - (intptr_t)victim;
        printf("%zu\t%zu\t%lld\t%lld\t0x%03llx\t0x%03llx\t%zu\t%lld\t0x%03llx\t0x%03llx\n",
               i,
               raw_list[i],
               (long long)cand_delta,
               (long long)(cand_delta * 64ll),
               (unsigned long long)(((uintptr_t)btb_stub_table[raw_list[i]] >> 3) & 0x3ffull),
               (unsigned long long)(((uintptr_t)btb_stub_table[raw_list[i]] >> 3) & 0x1ffull),
               matched_ctrl[i],
               (long long)ctrl_delta,
               (unsigned long long)(((uintptr_t)btb_stub_table[matched_ctrl[i]] >> 3) & 0x3ffull),
               (unsigned long long)(((uintptr_t)btb_stub_table[matched_ctrl[i]] >> 3) & 0x1ffull));
    }

    for (size_t i = 0; i < pool_limit; i++) {
        const size_t attack_one[1] = {raw_list[i]};
        const size_t ctrl_one[1] = {matched_ctrl[i]};

        items[i].raw_pos = i;
        items[i].cand = raw_list[i];
        items[i].ctrl = matched_ctrl[i];
        items[i].delta_stub = (intptr_t)raw_list[i] - (intptr_t)victim;
        items[i].attack_avg = measure_probe_avg_for_attackers(timer,
                                                              victim,
                                                              attack_one,
                                                              1,
                                                              samples,
                                                              batch_rounds,
                                                              self_train_reps,
                                                              attacker_reps);
        items[i].control_avg = measure_probe_avg_for_attackers(timer,
                                                               victim,
                                                               ctrl_one,
                                                               1,
                                                               samples,
                                                               batch_rounds,
                                                               self_train_reps,
                                                               attacker_reps);
        items[i].delta = items[i].attack_avg - items[i].control_avg;
    }

    qsort(items, pool_limit, sizeof(*items), cmp_btb_refine_item_desc);

    print_section("single candidate scores");
    printf("rank\traw_pos\tcand_idx\tmatched_ctrl\tattack_avg\tcontrol_avg\tdelta\n");
    for (size_t i = 0; i < pool_limit; i++) {
        printf("%zu\t%zu\t%zu\t%zu\t%.6f\t%.6f\t%.6f\n",
               i + 1,
               items[i].raw_pos,
               items[i].cand,
               items[i].ctrl,
               items[i].attack_avg,
               items[i].control_avg,
               items[i].delta);
    }

    print_section("prefix refine");
    printf("prefix_k\tattack_avg\tcontrol_avg\tdelta\tselected_candidates\n");
    {
        size_t *attack_prefix = (size_t *)calloc(pool_limit, sizeof(*attack_prefix));
        size_t *ctrl_prefix = (size_t *)calloc(pool_limit, sizeof(*ctrl_prefix));

        if (!attack_prefix || !ctrl_prefix) {
            fprintf(stderr, "btb_refine: oom\n");
            free(attack_prefix);
            free(ctrl_prefix);
            free(row9_list);
            free(idx10_list);
            free(control_list);
            free(matched_ctrl);
            free(items);
            return 1;
        }

        for (size_t k = 1; k <= pool_limit; k++) {
            double attack_avg;
            double control_avg;

            for (size_t i = 0; i < k; i++) {
                attack_prefix[i] = items[i].cand;
                ctrl_prefix[i] = items[i].ctrl;
            }

            attack_avg = measure_probe_avg_for_attackers(timer,
                                                         victim,
                                                         attack_prefix,
                                                         k,
                                                         samples,
                                                         batch_rounds,
                                                         self_train_reps,
                                                         attacker_reps);
            control_avg = measure_probe_avg_for_attackers(timer,
                                                          victim,
                                                          ctrl_prefix,
                                                          k,
                                                          samples,
                                                          batch_rounds,
                                                          self_train_reps,
                                                          attacker_reps);
            printf("%zu\t%.6f\t%.6f\t%.6f\t",
                   k,
                   attack_avg,
                   control_avg,
                   attack_avg - control_avg);
            for (size_t i = 0; i < k; i++) {
                printf("%zu", items[i].cand);
                if (i + 1 != k)
                    printf(",");
            }
            printf("\n");
        }

        free(attack_prefix);
        free(ctrl_prefix);
    }

    free(row9_list);
    free(idx10_list);
    free(control_list);
    free(matched_ctrl);
    free(items);
    return 0;
}

static void usage(const char *prog)
{
    fprintf(stderr,
            "usage:\n"
            "  %s icache [total_calls]\n"
            "  %s bht [pattern|all] [footprint_stubs] [total_calls] [warmup_calls]\n"
            "  %s btb [victim] [k] [samples] [batch_rounds] [self_train_reps] [attacker_reps]\n"
            "  %s btb_refine [victim] [idx10|row9] [pool_limit] [samples] [batch_rounds] [self_train_reps] [attacker_reps]\n",
            prog,
            prog,
            prog,
            prog);
}

/* cmd_icache：
 * 用一组不同大小的 BTB stub footprint 当作“取指工作集”，
 * 先计时、再计 perf，观察 footprint 扩大时前端/I-cache/BTB 相关指标如何变化。
 *
 * 同时回答原问题：本文件里原先那些输出、perf 初始化、调度设置辅助逻辑，
 * 已经被上移到 paper 根目录共享头文件，本文件现在只保留命令实现和必要的 workload。 */
static int cmd_icache(int argc,
                      char **argv,
                      const struct timer_ctx *timer,
                      struct perf_session *ps)
{
    static const size_t k_default_footprints[] = {32, 64, 128, 256, 512, 1024, 1536};
    struct icache_case {
        size_t footprint;
        size_t step;
        uint64_t elapsed_ticks;
        int valid;
    } cases[sizeof(k_default_footprints) / sizeof(k_default_footprints[0])] = {{0}};
    const size_t n = (size_t)btb_stub_count;
    uint64_t total_calls = 262144;

    if (argc > 2)
        total_calls = strtoull(argv[2], NULL, 0);
    if (total_calls == 0) {
        fprintf(stderr, "icache: total_calls must be > 0\n");
        return 1;
    }

    for (size_t i = 0; i < sizeof(k_default_footprints) / sizeof(k_default_footprints[0]); i++) {
        const size_t footprint = k_default_footprints[i];
        const uint64_t warm_calls = (footprint * 8ull > 16384ull) ? (footprint * 8ull) : 16384ull;
        struct icache_workload wl;
        struct measure_result mr;

        if (footprint == 0 || footprint > n)
            continue;

        cases[i].footprint = footprint;
        cases[i].step = choose_coprime_step(footprint);

        warm_icache_footprint(footprint, warm_calls);
        wl.footprint = footprint;
        wl.step = cases[i].step;
        wl.total_calls = total_calls;
        if (run_timed_only(timer, run_icache_workload, &wl, &mr) != 0) {
            fprintf(stderr, "icache: timed measurement failed\n");
            return 1;
        }
        cases[i].elapsed_ticks = mr.elapsed_ticks;
        cases[i].valid = 1;
    }
    print_section("run config");
    print_kv_str("mode", "icache");
    print_kv_str("timer_backend", timer->name);
    print_kv_u64("btb_stub_count", n);
    print_kv_u64("total_calls", total_calls);
    print_perf_support(ps);

    print_section("icache results");
    printf("footprint_stubs	footprint_bytes	total_calls	elapsed_ticks	elapsed_per_call	");
    print_perf_table_header();

    for (size_t i = 0; i < sizeof(k_default_footprints) / sizeof(k_default_footprints[0]); i++) {
        const uint64_t warm_calls = (cases[i].footprint * 8ull > 16384ull) ? (cases[i].footprint * 8ull) : 16384ull;
        struct icache_workload wl;

        if (!cases[i].valid)
            continue;

        warm_icache_footprint(cases[i].footprint, warm_calls);
        wl.footprint = cases[i].footprint;
        wl.step = cases[i].step;
        wl.total_calls = total_calls;
        if (run_perf_only(ps, run_icache_workload, &wl) != 0) {
            fprintf(stderr, "icache: perf measurement failed\n");
            return 1;
        }
        printf("%zu	%llu	%llu	%llu	%.6f	",
               cases[i].footprint,
               (unsigned long long)(cases[i].footprint * 64ull),
               (unsigned long long)total_calls,
               (unsigned long long)cases[i].elapsed_ticks,
               (double)cases[i].elapsed_ticks / (double)total_calls);
        print_perf_table_values(ps);
    }

    return 0;
}

/* cmd_bht：
 * 固定一个 BHT stub footprint，分别以 always_t / always_nt / alt / random 方向模式驱动它，
 * 比较每种模式的时间与 perf 计数差异。若参数写 all，就顺次把四种模式都跑一遍。 */
static int cmd_bht(int argc,
                   char **argv,
                   const struct timer_ctx *timer,
                   struct perf_session *ps)
{
    struct bht_case {
        enum bht_pattern pattern;
        size_t step;
        uint64_t elapsed_ticks;
        uint64_t taken_calls;
        uint64_t nt_calls;
    } cases[4];
    enum bht_pattern pattern = BHT_PATTERN_ALL;
    const size_t n = (size_t)bht_stub_count;
    size_t footprint = 64;
    uint64_t total_calls = 262144;
    uint64_t warmup_calls = 32768;
    enum bht_pattern patterns[4] = {
        BHT_PATTERN_ALWAYS_T,
        BHT_PATTERN_ALWAYS_NT,
        BHT_PATTERN_ALT,
        BHT_PATTERN_RANDOM,
    };
    size_t begin = 0;
    size_t end = 4;
    size_t case_count = 0;

    if (argc > 2)
        pattern = parse_bht_pattern(argv[2]);
    if (argc > 3)
        footprint = (size_t)strtoull(argv[3], NULL, 0);
    if (argc > 4)
        total_calls = strtoull(argv[4], NULL, 0);
    if (argc > 5)
        warmup_calls = strtoull(argv[5], NULL, 0);

    if (footprint == 0 || footprint > n || total_calls == 0 || warmup_calls == 0) {
        fprintf(stderr, "bht: invalid args or footprint too large (n=%zu)\n", n);
        return 1;
    }

    if (pattern != BHT_PATTERN_ALL) {
        patterns[0] = pattern;
        begin = 0;
        end = 1;
    }

    for (size_t i = begin; i < end; i++) {
        const enum bht_pattern cur = patterns[i];
        const size_t step = choose_coprime_step(footprint);
        struct bht_workload warm;
        struct bht_workload run;
        struct measure_result mr;

        warm.pattern = cur;
        warm.footprint = footprint;
        warm.step = step;
        warm.total_calls = warmup_calls;
        warm.seed = k_bht_default_seed;
        warm.taken_calls = 0;
        warm.nt_calls = 0;
        run_bht_workload(&warm);

        run.pattern = cur;
        run.footprint = footprint;
        run.step = step;
        run.total_calls = total_calls;
        run.seed = k_bht_default_seed;
        run.taken_calls = 0;
        run.nt_calls = 0;
        if (run_timed_only(timer, run_bht_workload, &run, &mr) != 0) {
            fprintf(stderr, "bht: timed measurement failed\n");
            return 1;
        }

        cases[case_count].pattern = cur;
        cases[case_count].step = step;
        cases[case_count].elapsed_ticks = mr.elapsed_ticks;
        cases[case_count].taken_calls = run.taken_calls;
        cases[case_count].nt_calls = run.nt_calls;
        case_count++;
    }
    print_section("run config");
    print_kv_str("mode", "bht");
    print_kv_str("timer_backend", timer->name);
    print_kv_u64("bht_stub_count", n);
    print_kv_str("requested_pattern", bht_pattern_name(pattern));
    print_kv_u64("footprint_stubs", footprint);
    print_kv_u64("total_calls", total_calls);
    print_kv_u64("warmup_calls", warmup_calls);
    print_kv_str("flag_semantics", "0=taken, 1=not-taken");
    print_perf_support(ps);

    print_section("bht results");
    printf("pattern	footprint_stubs	total_calls	warmup_calls	taken_calls	nt_calls	elapsed_ticks	elapsed_per_call	");
    print_perf_table_header();

    for (size_t i = 0; i < case_count; i++) {
        struct bht_workload warm;
        struct bht_workload run;

        warm.pattern = cases[i].pattern;
        warm.footprint = footprint;
        warm.step = cases[i].step;
        warm.total_calls = warmup_calls;
        warm.seed = k_bht_default_seed;
        warm.taken_calls = 0;
        warm.nt_calls = 0;
        run_bht_workload(&warm);

        run.pattern = cases[i].pattern;
        run.footprint = footprint;
        run.step = cases[i].step;
        run.total_calls = total_calls;
        run.seed = k_bht_default_seed;
        run.taken_calls = 0;
        run.nt_calls = 0;
        if (run_perf_only(ps, run_bht_workload, &run) != 0) {
            fprintf(stderr, "bht: perf measurement failed\n");
            return 1;
        }
        printf("%s	%zu	%llu	%llu	%llu	%llu	%llu	%.6f	",
               bht_pattern_name(cases[i].pattern),
               footprint,
               (unsigned long long)total_calls,
               (unsigned long long)warmup_calls,
               (unsigned long long)cases[i].taken_calls,
               (unsigned long long)cases[i].nt_calls,
               (unsigned long long)cases[i].elapsed_ticks,
               (double)cases[i].elapsed_ticks / (double)total_calls);
        print_perf_table_values(ps);
    }

    return 0;
}

/* cmd_btb：
 * 选定一个 victim BTB stub，然后构造三类 attacker 集合：
 * control、row9_only、idx10。
 * 先对 victim 自训练，再用 attacker 扰动，最后 probe victim，
 * 以区分“仅 9-bit 片段相同”和“完整 10-bit index 相同”对 BTB 的影响。 */
static int cmd_btb(int argc,
                   char **argv,
                   const struct timer_ctx *timer,
                   struct perf_session *ps)
{
    struct btb_case {
        const char *kind_name;
        const size_t *list;
        uint64_t probe_total;
        uint64_t elapsed_ticks;
    } cases[3];
    const size_t n = (size_t)btb_stub_count;
    size_t victim = n / 3;
    size_t k = 4;
    int samples = 1000;
    int batch_rounds = 32;
    int self_train_reps = 1024;
    int attacker_reps = 64;
    size_t alloc_count;
    size_t *row9_list;
    size_t *idx10_list;
    size_t *control_list;
    size_t row9_count;
    size_t idx10_count;
    size_t control_count;
    double control_probe_avg = -1.0;
    double row9_probe_avg = -1.0;
    double idx10_probe_avg = -1.0;

    if (argc > 2)
        victim = (size_t)strtoull(argv[2], NULL, 0) % n;
    if (argc > 3)
        k = (size_t)strtoull(argv[3], NULL, 0);
    if (argc > 4)
        samples = atoi(argv[4]);
    if (argc > 5)
        batch_rounds = atoi(argv[5]);
    if (argc > 6)
        self_train_reps = atoi(argv[6]);
    if (argc > 7)
        attacker_reps = atoi(argv[7]);

    if (n < 1024 || samples <= 0 || batch_rounds <= 0 ||
        self_train_reps <= 0 || attacker_reps <= 0) {
        fprintf(stderr, "btb: invalid args or not enough stubs (n=%zu)\n", n);
        return 1;
    }

    alloc_count = ((k > 0) ? k : 1) + 8;
    row9_list = (size_t *)calloc(alloc_count, sizeof(*row9_list));
    idx10_list = (size_t *)calloc(alloc_count, sizeof(*idx10_list));
    control_list = (size_t *)calloc(alloc_count, sizeof(*control_list));
    if (!row9_list || !idx10_list || !control_list) {
        fprintf(stderr, "btb: oom\n");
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
            fprintf(stderr, "btb: oom\n");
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

    if (row9_count < k || idx10_count < k || control_count < k) {
        fprintf(stderr,
                "btb: not enough candidates row9=%zu idx10=%zu control=%zu need=%zu\n",
                row9_count,
                idx10_count,
                control_count,
                k);
        free(row9_list);
        free(idx10_list);
        free(control_list);
        return 1;
    }

    cases[0].kind_name = "control";
    cases[0].list = control_list;
    cases[1].kind_name = "row9";
    cases[1].list = row9_list;
    cases[2].kind_name = "idx10";
    cases[2].list = idx10_list;

    for (int kind = 0; kind < 3; kind++) {
        struct btb_perf_workload wl;
        struct measure_result mr;
        const size_t victim_only[1] = {victim};

        warm_btb_indices(victim_only, 1);
        if (k > 0)
            warm_btb_indices(cases[kind].list, k);

        wl.timer = timer;
        wl.victim = victim;
        wl.attackers = cases[kind].list;
        wl.attacker_count = k;
        wl.samples = samples;
        wl.batch_rounds = batch_rounds;
        wl.self_train_reps = self_train_reps;
        wl.attacker_reps = attacker_reps;
        wl.probe_total = 0;
        if (run_timed_only(timer, run_btb_perf_workload, &wl, &mr) != 0) {
            fprintf(stderr, "btb: timed measurement failed for %s\n", cases[kind].kind_name);
            free(row9_list);
            free(idx10_list);
            free(control_list);
            return 1;
        }

        cases[kind].probe_total = wl.probe_total;
        cases[kind].elapsed_ticks = mr.elapsed_ticks;
    }
    print_section("run config");
    print_kv_str("mode", "btb");
    print_kv_str("timer_backend", timer->name);
    print_kv_u64("btb_stub_count", n);
    print_kv_u64("victim_idx", victim);
    print_kv_hex("victim_addr", (uint64_t)(uintptr_t)btb_stub_table[victim]);
    print_kv_hex("victim_pc_12_3", (uint64_t)(((uintptr_t)btb_stub_table[victim] >> 3) & 0x3ffull));
    print_kv_hex("victim_pc_11_3", (uint64_t)(((uintptr_t)btb_stub_table[victim] >> 3) & 0x1ffull));
    print_kv_u64("k", k);
    print_kv_u64("samples", (uint64_t)samples);
    print_kv_u64("batch_rounds", (uint64_t)batch_rounds);
    print_kv_u64("self_train_reps", (uint64_t)self_train_reps);
    print_kv_u64("attacker_reps", (uint64_t)attacker_reps);
    print_kv_u64("row9_candidates", row9_count);
    print_kv_u64("idx10_candidates", idx10_count);
    print_kv_u64("control_candidates", control_count);
    print_index_preview("row9_preview", row9_list, row9_count, (k > 0) ? k : 4);
    print_index_preview("idx10_preview", idx10_list, idx10_count, (k > 0) ? k : 4);
    print_index_preview("control_preview", control_list, control_count, (k > 0) ? k : 4);
    print_perf_support(ps);

    print_section("btb results");
    printf("kind	k	samples	batch_rounds	self_train_reps	attacker_reps	probe_total_ticks	probe_avg_ticks	wall_elapsed_ticks	wall_ticks_per_sample	");
    print_perf_table_header();

    for (int kind = 0; kind < 3; kind++) {
        struct btb_count_workload perf_wl;
        const size_t victim_only[1] = {victim};
        double probe_avg = (double)cases[kind].probe_total / (double)samples;

        warm_btb_indices(victim_only, 1);
        if (k > 0)
            warm_btb_indices(cases[kind].list, k);
        perf_wl.victim = victim;
        perf_wl.attackers = cases[kind].list;
        perf_wl.attacker_count = k;
        perf_wl.samples = samples;
        perf_wl.batch_rounds = batch_rounds;
        perf_wl.self_train_reps = self_train_reps;
        perf_wl.attacker_reps = attacker_reps;
        if (run_perf_only(ps, run_btb_count_workload, &perf_wl) != 0) {
            fprintf(stderr, "btb: perf measurement failed for %s\n", cases[kind].kind_name);
            free(row9_list);
            free(idx10_list);
            free(control_list);
            return 1;
        }

        if (kind == 0)
            control_probe_avg = probe_avg;
        else if (kind == 1)
            row9_probe_avg = probe_avg;
        else
            idx10_probe_avg = probe_avg;
        printf("%s	%zu	%d	%d	%d	%d	%llu	%.6f	%llu	%.6f	",
               cases[kind].kind_name,
               k,
               samples,
               batch_rounds,
               self_train_reps,
               attacker_reps,
               (unsigned long long)cases[kind].probe_total,
               probe_avg,
               (unsigned long long)cases[kind].elapsed_ticks,
               (double)cases[kind].elapsed_ticks / (double)samples);
        print_perf_table_values(ps);
    }
    print_section("btb delta summary");
    print_kv_double("row9_minus_control_probe_avg", row9_probe_avg - control_probe_avg);
    print_kv_double("idx10_minus_control_probe_avg", idx10_probe_avg - control_probe_avg);
    print_kv_double("idx10_minus_row9_probe_avg", idx10_probe_avg - row9_probe_avg);

    free(row9_list);
    free(idx10_list);
    free(control_list);
    return 0;
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    struct perf_session ps;
    int rc = 1;

    if (argc < 2) {
        usage(argv[0]);
        return 1;
    }

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if (init_fast_timer(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }
    if (perf_session_init(&ps) != 0) {
        fprintf(stderr, "perf init failed\n");
        timer_close(&timer);
        return 1;
    }

    if (!strcasecmp(argv[1], "icache")) {
        rc = cmd_icache(argc, argv, &timer, &ps);
    } else if (!strcasecmp(argv[1], "bht")) {
        rc = cmd_bht(argc, argv, &timer, &ps);
    } else if (!strcasecmp(argv[1], "btb")) {
        rc = cmd_btb(argc, argv, &timer, &ps);
    } else if (!strcasecmp(argv[1], "btb_refine")) {
        rc = cmd_btb_refine(argc, argv, &timer);
    } else {
        usage(argv[0]);
        rc = 1;
    }

    perf_session_close(&ps);
    timer_close(&timer);
    return rc;
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
