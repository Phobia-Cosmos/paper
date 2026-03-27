#define _GNU_SOURCE

#include "../../paper_btb_kernel_probe.h"
#include "../../paper_runtime_helpers.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/syscall.h>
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

enum perf_idx {
    PERF_CYCLES = 0,
    PERF_INST_BRANCH_MISP,
    PERF_INST_BRANCH,
    PERF_IFU_STALL,
    PERF_NR,
};

struct perf_counter {
    int fd;
    uint64_t value;
    uint64_t time_enabled;
    uint64_t time_running;
    double scaled;
};

struct perf_read_value {
    uint64_t value;
    uint64_t time_enabled;
    uint64_t time_running;
};

struct perf_session_k {
    uint64_t cpu_pmu_type;
    struct perf_counter ctr[PERF_NR];
};

struct attack_pool {
    size_t *idxs;
    size_t count;
    unsigned idx10;
};

static const char *mode_name(enum attack_mode mode)
{
    switch (mode) {
    case MODE_SELF:
        return "self";
    case MODE_CONTROL:
        return "control";
    case MODE_ROW9:
        return "row9";
    case MODE_EXACT:
        return "exact";
    case MODE_NR:
        break;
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

static int perf_open_one(struct perf_session_k *ps,
                         enum perf_idx idx,
                         uint32_t type,
                         uint64_t config)
{
    struct perf_event_attr attr;
    int fd;

    memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = type;
    attr.config = config;
    attr.disabled = 1;
    attr.exclude_user = 1;
    attr.exclude_hv = 1;
    attr.exclude_idle = 1;
    attr.read_format = PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;

    fd = (int)syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0);
    if (fd < 0) {
        fprintf(stderr, "perf_event_open idx=%d failed: %s\n", idx, strerror(errno));
        return -1;
    }

    ps->ctr[idx].fd = fd;
    return 0;
}

static int perf_session_init_k(struct perf_session_k *ps)
{
    memset(ps, 0, sizeof(*ps));
    for (size_t i = 0; i < PERF_NR; i++)
        ps->ctr[i].fd = -1;

    ps->cpu_pmu_type = read_decimal_file_u64("/sys/bus/event_source/devices/cpu/type");
    if (ps->cpu_pmu_type == 0) {
        fprintf(stderr, "cpu pmu type unavailable\n");
        return -1;
    }

    if (perf_open_one(ps, PERF_CYCLES, PERF_TYPE_HARDWARE, PERF_COUNT_HW_CPU_CYCLES) != 0)
        return -1;
    if (perf_open_one(ps, PERF_INST_BRANCH_MISP, (uint32_t)ps->cpu_pmu_type, 0x6) != 0)
        return -1;
    if (perf_open_one(ps, PERF_INST_BRANCH, (uint32_t)ps->cpu_pmu_type, 0x7) != 0)
        return -1;
    if (perf_open_one(ps, PERF_IFU_STALL, (uint32_t)ps->cpu_pmu_type, 0x27) != 0)
        return -1;

    return 0;
}

static void perf_session_close_k(struct perf_session_k *ps)
{
    for (size_t i = 0; i < PERF_NR; i++) {
        if (ps->ctr[i].fd >= 0) {
            close(ps->ctr[i].fd);
            ps->ctr[i].fd = -1;
        }
    }
}

static int perf_begin_k(struct perf_session_k *ps)
{
    for (size_t i = 0; i < PERF_NR; i++) {
        struct perf_counter *c = &ps->ctr[i];

        c->value = 0;
        c->time_enabled = 0;
        c->time_running = 0;
        c->scaled = 0.0;
        if (ioctl(c->fd, PERF_EVENT_IOC_RESET, 0) != 0)
            return -1;
        if (ioctl(c->fd, PERF_EVENT_IOC_ENABLE, 0) != 0)
            return -1;
    }
    return 0;
}

static int perf_end_k(struct perf_session_k *ps)
{
    for (size_t i = 0; i < PERF_NR; i++) {
        struct perf_counter *c = &ps->ctr[i];
        struct perf_read_value rv;
        ssize_t nr;

        if (ioctl(c->fd, PERF_EVENT_IOC_DISABLE, 0) != 0)
            return -1;
        nr = read(c->fd, &rv, sizeof(rv));
        if (nr != (ssize_t)sizeof(rv))
            return -1;

        c->value = rv.value;
        c->time_enabled = rv.time_enabled;
        c->time_running = rv.time_running;
        if (rv.time_enabled == 0 || rv.time_running == 0 || rv.time_enabled == rv.time_running) {
            c->scaled = (double)rv.value;
        } else {
            c->scaled = (double)rv.value * (double)rv.time_enabled / (double)rv.time_running;
        }
    }
    return 0;
}

static double perf_scaled(const struct perf_session_k *ps, enum perf_idx idx)
{
    return ps->ctr[idx].scaled;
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

static void run_mode_block(int fd,
                           enum attack_mode mode,
                           const struct attack_pool *control_pool,
                           const struct attack_pool *row9_pool,
                           const struct attack_pool *exact_pool,
                           int self_train_reps,
                           int attacker_reps,
                           int samples)
{
    const struct attack_pool *pool = NULL;

    switch (mode) {
    case MODE_SELF:
        pool = NULL;
        break;
    case MODE_CONTROL:
        pool = control_pool;
        break;
    case MODE_ROW9:
        pool = row9_pool;
        break;
    case MODE_EXACT:
        pool = exact_pool;
        break;
    case MODE_NR:
        return;
    }

    for (int s = 0; s < samples; s++) {
        train_self(fd, (uint64_t)self_train_reps);
        if (pool)
            run_stub_list(pool->idxs, pool->count, attacker_reps);
        probe_once(fd);
    }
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
    unsigned kernel_idx10;
    unsigned kernel_row9;
    unsigned kernel_branch_off;
    struct attack_pool pools[MODE_NR];
    struct perf_session_k ps;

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

    if (perf_session_init_k(&ps) != 0) {
        fprintf(stderr, "perf init failed (run as root)\n");
        return 1;
    }

    printf("victim_pc=0x%llx idx10=0x%03x row9=0x%03x kernel_branch_off=%u user_branch_off=%u samples=%d k=%zu reps=%d\n",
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
    printf("rep,mode,cycles_k,r6_k,r7_k,r27_k,misp_rate,cycles_per_branch,stall_per_branch\n");

    for (int rep = 1; rep <= reps; rep++) {
        for (int j = 0; j < 4; j++) {
            const enum attack_mode mode = (enum attack_mode)((j + (rep % 4)) % 4);
            const char *name = mode_name(mode);
            double cycles;
            double r6;
            double r7;
            double r27;
            double misp_rate;
            double cycles_per_branch;
            double stall_per_branch;

            if (perf_begin_k(&ps) != 0) {
                fprintf(stderr, "perf begin failed\n");
                return 1;
            }
            run_mode_block(fd,
                           mode,
                           &pools[MODE_CONTROL],
                           &pools[MODE_ROW9],
                           &pools[MODE_EXACT],
                           self_train_reps,
                           attacker_reps,
                           samples);
            if (perf_end_k(&ps) != 0) {
                fprintf(stderr, "perf end failed\n");
                return 1;
            }

            cycles = perf_scaled(&ps, PERF_CYCLES);
            r6 = perf_scaled(&ps, PERF_INST_BRANCH_MISP);
            r7 = perf_scaled(&ps, PERF_INST_BRANCH);
            r27 = perf_scaled(&ps, PERF_IFU_STALL);
            misp_rate = (r7 > 0.0) ? (r6 / r7) : -1.0;
            cycles_per_branch = (r7 > 0.0) ? (cycles / r7) : -1.0;
            stall_per_branch = (r7 > 0.0) ? (r27 / r7) : -1.0;

            printf("%d,%s,%.3f,%.3f,%.3f,%.3f,%.6f,%.6f,%.6f\n",
                   rep,
                   name,
                   cycles,
                   r6,
                   r7,
                   r27,
                   misp_rate,
                   cycles_per_branch,
                   stall_per_branch);
            fflush(stdout);
        }
    }

    perf_session_close_k(&ps);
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
