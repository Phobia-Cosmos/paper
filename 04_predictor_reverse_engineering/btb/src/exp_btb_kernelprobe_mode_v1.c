#define _GNU_SOURCE

#include "../../paper_btb_kernel_probe.h"

#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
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

static enum attack_mode parse_mode(const char *s)
{
    if (!s || strcmp(s, "self") == 0)
        return MODE_SELF;
    if (strcmp(s, "control") == 0)
        return MODE_CONTROL;
    if (strcmp(s, "row9") == 0 || strcmp(s, "row9_only") == 0)
        return MODE_ROW9;
    if (strcmp(s, "exact") == 0 || strcmp(s, "idx10") == 0)
        return MODE_EXACT;

    fprintf(stderr, "unknown mode: %s\n", s);
    exit(1);
}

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

static size_t build_pool_fixed_idx10(unsigned want_idx10,
                                     size_t *out,
                                     size_t limit)
{
    const size_t n = (size_t)btb_slot_stub_count;
    size_t count = 0;

    for (size_t i = 0; i < n && count < limit; i++) {
        const uintptr_t pc = stub_src_pc(i);

        if (src_idx10(pc) != want_idx10)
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
    for (size_t i = 0; i < n; i++) {
        const uintptr_t pc = stub_src_pc(i);
        const unsigned idx10 = src_idx10(pc);

        counts[idx10]++;
    }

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
        const uintptr_t pc = stub_src_pc(i);

        if (src_idx10(pc) != best_idx10)
            continue;
        out[count++] = i;
    }

    return count;
}

int main(int argc, char **argv)
{
    const size_t n = (size_t)btb_slot_stub_count;
    enum attack_mode mode = MODE_SELF;
    int fd = -1;
    int self_train_reps = 64;
    int attacker_reps = 32;
    int samples = 2000;
    size_t k = 1;
    struct paper_bkbp_info info;
    unsigned kernel_idx10;
    unsigned kernel_row9;
    unsigned kernel_branch_off;
    unsigned selected_idx10 = 0;
    size_t *pool;
    size_t pool_count = 0;

    if (argc > 1)
        mode = parse_mode(argv[1]);
    if (argc > 2)
        self_train_reps = atoi(argv[2]);
    if (argc > 3)
        attacker_reps = atoi(argv[3]);
    if (argc > 4)
        samples = atoi(argv[4]);
    if (argc > 5)
        k = (size_t)strtoull(argv[5], NULL, 0);

    if (n < 512 || self_train_reps <= 0 || attacker_reps <= 0 || samples <= 0 || k == 0) {
        fprintf(stderr, "invalid arguments or too few stubs\n");
        return 1;
    }

    try_pin_cpu0();
    try_realtime();
    try_nice();

    fd = open(PAPER_BKBP_DEFAULT_DEVICE, O_RDWR);
    if (fd < 0) {
        perror("open kernel probe device");
        return 1;
    }

    query_info(fd, &info);
    kernel_idx10 = src_idx10((uintptr_t)info.victim_pc);
    kernel_row9 = src_row9((uintptr_t)info.victim_pc);
    kernel_branch_off = (unsigned)(info.branch_offset_in_line & 0x3fu);

    pool = (size_t *)calloc(n, sizeof(*pool));
    if (!pool) {
        fprintf(stderr, "oom\n");
        close(fd);
        return 1;
    }

    if (mode != MODE_SELF) {
        switch (mode) {
        case MODE_CONTROL:
            pool_count = build_pool_control(kernel_idx10,
                                            kernel_row9,
                                            pool,
                                            n,
                                            &selected_idx10);
            break;
        case MODE_ROW9:
            selected_idx10 = kernel_idx10 ^ 0x200u;
            pool_count = build_pool_fixed_idx10(selected_idx10, pool, n);
            break;
        case MODE_EXACT:
            selected_idx10 = kernel_idx10;
            pool_count = build_pool_fixed_idx10(selected_idx10, pool, n);
            break;
        case MODE_SELF:
            break;
        }
        if (pool_count < k) {
            fprintf(stderr, "not enough candidates for mode=%s have=%zu need=%zu\n",
                    mode_name(mode), pool_count, k);
            free(pool);
            close(fd);
            return 1;
        }
    }

    fprintf(stderr,
            "mode=%s victim_pc=0x%llx idx10=0x%03x row9=0x%03x kernel_branch_off=%u user_branch_off=%u samples=%d k=%zu\n",
            mode_name(mode),
            (unsigned long long)info.victim_pc,
            kernel_idx10,
            kernel_row9,
            kernel_branch_off,
            k_user_stub_branch_off,
            samples,
            k);
    if (mode != MODE_SELF) {
        fprintf(stderr,
                "selected_pool_idx10=0x%03x selected_pool_row9=0x%03x\n",
                selected_idx10,
                selected_idx10 & 0x1ffu);
        for (size_t i = 0; i < k; i++) {
            const uintptr_t pc = stub_src_pc(pool[i]);
            fprintf(stderr,
                    "selected[%zu]: idx=%zu src_pc=0x%llx pc_12_3=0x%03x pc_11_3=0x%03x low3=%u\n",
                    i,
                    pool[i],
                    (unsigned long long)pc,
                    src_idx10(pc),
                    src_row9(pc),
                    src_low3(pc));
        }
    }

    for (int s = 0; s < samples; s++) {
        train_self(fd, (uint64_t)self_train_reps);
        if (mode != MODE_SELF)
            run_stub_list(pool, k, attacker_reps);
        probe_once(fd);
    }

    printf("mode=%s samples=%d k=%zu done sink=%llu\n",
           mode_name(mode), samples, k, (unsigned long long)g_sink);

    free(pool);
    close(fd);
    return 0;
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
