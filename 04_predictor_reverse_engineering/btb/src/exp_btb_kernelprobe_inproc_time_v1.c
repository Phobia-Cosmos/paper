#define _GNU_SOURCE

#include "../../paper_btb_kernel_probe.h"
#include "../../paper_runtime_helpers.h"
#include "timer_backend.h"

#include <fcntl.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#ifdef __riscv

typedef uint64_t (*btb_slot_repeat_fn)(uint64_t, uint64_t);

extern const uint64_t btb_slot_stub_count;
extern void *btb_slot_stub_table[];
extern btb_slot_repeat_fn btb_slot_repeat_table[];

static volatile uint64_t g_sink;
static const unsigned k_user_stub_branch_off = 16u;

enum attack_mode {
    MODE_SELF = 0,
    MODE_CONTROL,
    MODE_ROW9,
    MODE_EXACT,
    MODE_NR,
};

struct attack_pool {
    size_t *idxs;
    size_t count;
    unsigned idx10;
};

static const char *mode_name(enum attack_mode mode)
{
    switch (mode) {
    case MODE_SELF: return "self";
    case MODE_CONTROL: return "control";
    case MODE_ROW9: return "row9";
    case MODE_EXACT: return "exact";
    case MODE_NR: break;
    }
    return "unknown";
}

static inline uintptr_t stub_src_pc(size_t idx)
{
    return (uintptr_t)btb_slot_stub_table[idx] + (uintptr_t)k_user_stub_branch_off;
}

static inline unsigned src_idx10(uintptr_t pc)
{
    return (unsigned)((pc >> 3) & 0x3ffu);
}

static inline unsigned src_row9(uintptr_t pc)
{
    return (unsigned)((pc >> 3) & 0x1ffu);
}

static inline unsigned src_low3(uintptr_t pc)
{
    return (unsigned)(pc & 0x7u);
}

static int init_fast_timer(struct timer_ctx *timer)
{
    if (timer_init_preferred(timer, TIMER_RDCYCLE) == 0)
        return 0;
    return timer_init(timer);
}

static void run_stub_reps(size_t idx, int reps)
{
    uint64_t x = 1;
    x = btb_slot_repeat_table[idx](x, (uint64_t)reps);
    g_sink += x;
}

static void run_stub_list(const size_t *idxs, size_t count, int reps)
{
    for (size_t i = 0; i < count; i++)
        run_stub_reps(idxs[i], reps);
}

static void query_info(int fd, struct paper_bkbp_info *info)
{
    paper_bkbp_info_init(info);
    if (ioctl(fd, PAPER_BKBP_IOC_QUERY_INFO, info) != 0) {
        perror("QUERY_INFO");
        exit(1);
    }
    if (info->status != PAPER_BKBP_STATUS_OK) {
        fprintf(stderr, "QUERY_INFO status=%d\n", info->status);
        exit(1);
    }
}

static void train_self(int fd, uint64_t reps)
{
    struct paper_bkbp_req req;
    paper_bkbp_req_init(&req, reps);
    if (ioctl(fd, PAPER_BKBP_IOC_TRAIN_SELF, &req) != 0) {
        perror("TRAIN_SELF");
        exit(1);
    }
    if (req.status != PAPER_BKBP_STATUS_OK) {
        fprintf(stderr, "TRAIN_SELF status=%d\n", req.status);
        exit(1);
    }
}

static void probe_once(int fd)
{
    struct paper_bkbp_req req;
    paper_bkbp_req_init(&req, 1);
    if (ioctl(fd, PAPER_BKBP_IOC_PROBE_ONCE, &req) != 0) {
        perror("PROBE_ONCE");
        exit(1);
    }
    if (req.status != PAPER_BKBP_STATUS_OK) {
        fprintf(stderr, "PROBE_ONCE status=%d\n", req.status);
        exit(1);
    }
    g_sink += req.cycles;
}

static size_t build_pool_fixed_idx10(unsigned want_idx10, size_t *out, size_t limit)
{
    const size_t n = (size_t)btb_slot_stub_count;
    size_t count = 0;
    for (size_t i = 0; i < n && count < limit; i++) {
        if (src_idx10(stub_src_pc(i)) != want_idx10)
            continue;
        out[count++] = i;
    }
    return count;
}

static size_t build_pool_control(unsigned kernel_idx10,
                                 unsigned kernel_row9,
                                 size_t *out,
                                 size_t limit,
                                 unsigned *chosen_idx10_out)
{
    const size_t n = (size_t)btb_slot_stub_count;
    unsigned counts[1024];
    unsigned best_idx10 = 0;
    unsigned best_count = 0;
    size_t count = 0;

    memset(counts, 0, sizeof(counts));
    for (size_t i = 0; i < n; i++)
        counts[src_idx10(stub_src_pc(i))]++;

    for (unsigned idx10 = 0; idx10 < 1024; idx10++) {
        if (idx10 == kernel_idx10)
            continue;
        if ((idx10 & 0x1ffu) == kernel_row9)
            continue;
        if (counts[idx10] > best_count) {
            best_count = counts[idx10];
            best_idx10 = idx10;
        }
    }

    if (chosen_idx10_out)
        *chosen_idx10_out = best_idx10;

    for (size_t i = 0; i < n && count < limit; i++) {
        if (src_idx10(stub_src_pc(i)) != best_idx10)
            continue;
        out[count++] = i;
    }
    return count;
}

static void print_pool_preview(const char *name, const struct attack_pool *pool, size_t k)
{
    printf("pool=%s idx10=0x%03x row9=0x%03x count=%zu\n",
           name, pool->idx10, pool->idx10 & 0x1ffu, pool->count);
    for (size_t i = 0; i < k && i < pool->count; i++) {
        const uintptr_t pc = stub_src_pc(pool->idxs[i]);
        printf("  [%zu] idx=%zu src_pc=0x%llx pc_12_3=0x%03x pc_11_3=0x%03x low3=%u\n",
               i,
               pool->idxs[i],
               (unsigned long long)pc,
               src_idx10(pc),
               src_row9(pc),
               src_low3(pc));
    }
}

static uint64_t run_mode_block(int fd,
                               const struct timer_ctx *timer,
                               enum attack_mode mode,
                               const struct attack_pool *control_pool,
                               const struct attack_pool *row9_pool,
                               const struct attack_pool *exact_pool,
                               int self_train_reps,
                               int attacker_reps,
                               int samples)
{
    const struct attack_pool *pool = NULL;
    uint64_t total_ticks = 0;

    switch (mode) {
    case MODE_SELF: pool = NULL; break;
    case MODE_CONTROL: pool = control_pool; break;
    case MODE_ROW9: pool = row9_pool; break;
    case MODE_EXACT: pool = exact_pool; break;
    case MODE_NR: return 0;
    }

    for (int s = 0; s < samples; s++) {
        uint64_t t0;
        uint64_t t1;

        train_self(fd, (uint64_t)self_train_reps);
        if (pool)
            run_stub_list(pool->idxs, pool->count, attacker_reps);
        t0 = timer_read(timer);
        probe_once(fd);
        t1 = timer_read(timer);
        total_ticks += (t1 - t0);
    }

    return total_ticks;
}

int main(int argc, char **argv)
{
    const size_t n = (size_t)btb_slot_stub_count;
    int fd = -1;
    int self_train_reps = 64;
    int attacker_reps = 32;
    int samples = 3000;
    int reps = 10;
    size_t k = 8;
    struct paper_bkbp_info info;
    struct timer_ctx timer;
    unsigned kernel_idx10;
    unsigned kernel_row9;
    unsigned kernel_branch_off;
    struct attack_pool pools[MODE_NR];

    if (argc > 1)
        self_train_reps = atoi(argv[1]);
    if (argc > 2)
        attacker_reps = atoi(argv[2]);
    if (argc > 3)
        samples = atoi(argv[3]);
    if (argc > 4)
        k = (size_t)strtoull(argv[4], NULL, 0);
    if (argc > 5)
        reps = atoi(argv[5]);

    if (n < 512 || self_train_reps <= 0 || attacker_reps <= 0 || samples <= 0 || reps <= 0 || k == 0) {
        fprintf(stderr, "invalid arguments or too few stubs\n");
        return 1;
    }

    try_pin_cpu0();
    try_realtime();
    try_nice();
    (void)mlockall(MCL_CURRENT | MCL_FUTURE);

    memset(pools, 0, sizeof(pools));
    for (size_t i = 0; i < MODE_NR; i++) {
        pools[i].idxs = (size_t *)calloc(n, sizeof(size_t));
        if (!pools[i].idxs) {
            fprintf(stderr, "oom\n");
            return 1;
        }
    }

    if (init_fast_timer(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }

    fd = open(PAPER_BKBP_DEFAULT_DEVICE, O_RDWR);
    if (fd < 0) {
        perror("open kernel probe device");
        return 1;
    }

    query_info(fd, &info);
    kernel_idx10 = src_idx10((uintptr_t)info.victim_pc);
    kernel_row9 = src_row9((uintptr_t)info.victim_pc);
    kernel_branch_off = (unsigned)(info.branch_offset_in_line & 0x3fu);

    pools[MODE_CONTROL].count = build_pool_control(kernel_idx10,
                                                   kernel_row9,
                                                   pools[MODE_CONTROL].idxs,
                                                   n,
                                                   &pools[MODE_CONTROL].idx10);
    pools[MODE_ROW9].idx10 = kernel_idx10 ^ 0x200u;
    pools[MODE_ROW9].count = build_pool_fixed_idx10(pools[MODE_ROW9].idx10,
                                                    pools[MODE_ROW9].idxs,
                                                    n);
    pools[MODE_EXACT].idx10 = kernel_idx10;
    pools[MODE_EXACT].count = build_pool_fixed_idx10(pools[MODE_EXACT].idx10,
                                                     pools[MODE_EXACT].idxs,
                                                     n);

    if (pools[MODE_CONTROL].count < k || pools[MODE_ROW9].count < k || pools[MODE_EXACT].count < k) {
        fprintf(stderr,
                "insufficient pools: control=%zu row9=%zu exact=%zu need=%zu\n",
                pools[MODE_CONTROL].count,
                pools[MODE_ROW9].count,
                pools[MODE_EXACT].count,
                k);
        return 1;
    }

    pools[MODE_CONTROL].count = k;
    pools[MODE_ROW9].count = k;
    pools[MODE_EXACT].count = k;

    printf("timer=%s victim_pc=0x%llx idx10=0x%03x row9=0x%03x kernel_branch_off=%u user_branch_off=%u samples=%d k=%zu reps=%d\n",
           timer.name,
           (unsigned long long)info.victim_pc,
           kernel_idx10,
           kernel_row9,
           kernel_branch_off,
           k_user_stub_branch_off,
           samples,
           k,
           reps);
    print_pool_preview("control", &pools[MODE_CONTROL], k);
    print_pool_preview("row9", &pools[MODE_ROW9], k);
    print_pool_preview("exact", &pools[MODE_EXACT], k);
    printf("rep,mode,probe_total_ticks,probe_avg_ticks\n");

    for (int rep = 1; rep <= reps; rep++) {
        for (int j = 0; j < 4; j++) {
            const enum attack_mode mode = (enum attack_mode)((j + (rep % 4)) % 4);
            const uint64_t total_ticks = run_mode_block(fd,
                                                        &timer,
                                                        mode,
                                                        &pools[MODE_CONTROL],
                                                        &pools[MODE_ROW9],
                                                        &pools[MODE_EXACT],
                                                        self_train_reps,
                                                        attacker_reps,
                                                        samples);
            const double avg_ticks = (double)total_ticks / (double)samples;
            printf("%d,%s,%llu,%.6f\n",
                   rep,
                   mode_name(mode),
                   (unsigned long long)total_ticks,
                   avg_ticks);
            fflush(stdout);
        }
    }

    timer_close(&timer);
    close(fd);
    for (size_t i = 0; i < MODE_NR; i++)
        free(pools[i].idxs);

    fprintf(stderr, "done sink=%llu\n", (unsigned long long)g_sink);
    return 0;
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
