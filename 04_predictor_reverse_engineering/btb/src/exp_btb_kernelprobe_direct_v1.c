#define _GNU_SOURCE

#include "../../paper_btb_kernel_probe.h"
#include "timer_backend.h"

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

enum attack_kind {
    KIND_SELF = 0,
    KIND_CONTROL,
    KIND_ROW9,
    KIND_EXACT,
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

static const char *kind_name(enum attack_kind kind)
{
    switch (kind) {
    case KIND_SELF:
        return "self";
    case KIND_CONTROL:
        return "control";
    case KIND_ROW9:
        return "row9";
    case KIND_EXACT:
        return "exact";
    }
    return "unknown";
}

static inline uintptr_t stub_src_pc(size_t idx, unsigned branch_off)
{
    return (uintptr_t)btb_slot_stub_table[idx] + (uintptr_t)branch_off;
}

static inline unsigned src_idx10(uintptr_t pc)
{
    return (unsigned)((pc >> 3) & 0x3ffu);
}

static inline unsigned src_row9(uintptr_t pc)
{
    return (unsigned)((pc >> 3) & 0x1ffu);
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

static int query_info(int fd, struct paper_bkbp_info *info)
{
    paper_bkbp_info_init(info);
    if (ioctl(fd, PAPER_BKBP_IOC_QUERY_INFO, info) != 0)
        return -1;
    if (info->status != PAPER_BKBP_STATUS_OK) {
        errno = EPROTO;
        return -1;
    }
    return 0;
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

static uint64_t probe_once(int fd)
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
    return req.cycles;
}

static size_t build_pool(enum attack_kind kind,
                         unsigned kernel_idx10,
                         unsigned kernel_row9,
                         unsigned kernel_branch_off,
                         size_t *out,
                         size_t limit)
{
    const size_t n = (size_t)btb_slot_stub_count;
    size_t count = 0;

    for (size_t i = 0; i < n && count < limit; i++) {
        const uintptr_t pc = stub_src_pc(i, kernel_branch_off);
        const unsigned idx10 = src_idx10(pc);
        const unsigned row9 = src_row9(pc);

        switch (kind) {
        case KIND_SELF:
            break;
        case KIND_CONTROL:
            if (row9 == kernel_row9)
                continue;
            out[count++] = i;
            break;
        case KIND_ROW9:
            if (row9 != kernel_row9 || idx10 == kernel_idx10)
                continue;
            out[count++] = i;
            break;
        case KIND_EXACT:
            if (idx10 != kernel_idx10)
                continue;
            out[count++] = i;
            break;
        }
    }

    return count;
}

static void print_pool(const char *tag,
                       const size_t *idxs,
                       size_t count,
                       unsigned branch_off)
{
    for (size_t i = 0; i < count; i++) {
        const uintptr_t pc = stub_src_pc(idxs[i], branch_off);
        printf("%s[%zu]\tidx=%zu\tsrc_pc=0x%llx\tpc_12_3=0x%03x\tpc_11_3=0x%03x\n",
               tag,
               i,
               idxs[i],
               (unsigned long long)pc,
               src_idx10(pc),
               src_row9(pc));
    }
}

int main(int argc, char **argv)
{
    const size_t n = (size_t)btb_slot_stub_count;
    int fd = -1;
    int self_train_reps = 64;
    int attacker_reps = 32;
    int samples = 600;
    size_t max_k = 2;
    struct paper_bkbp_info info;
    unsigned kernel_idx10;
    unsigned kernel_row9;
    unsigned kernel_branch_off;
    size_t *control_pool;
    size_t *row9_pool;
    size_t *exact_pool;
    size_t control_count;
    size_t row9_count;
    size_t exact_count;

    if (argc > 1)
        self_train_reps = atoi(argv[1]);
    if (argc > 2)
        attacker_reps = atoi(argv[2]);
    if (argc > 3)
        samples = atoi(argv[3]);
    if (argc > 4)
        max_k = (size_t)strtoull(argv[4], NULL, 0);

    if (n < 512 || self_train_reps <= 0 || attacker_reps <= 0 || samples <= 0 || max_k == 0) {
        fprintf(stderr, "invalid args or too few stubs\n");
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

    if (query_info(fd, &info) != 0) {
        perror("QUERY_INFO");
        close(fd);
        return 1;
    }

    kernel_idx10 = src_idx10((uintptr_t)info.victim_pc);
    kernel_row9 = src_row9((uintptr_t)info.victim_pc);
    kernel_branch_off = (unsigned)(info.branch_offset_in_line & 0x3fu);

    control_pool = (size_t *)calloc(n, sizeof(*control_pool));
    row9_pool = (size_t *)calloc(n, sizeof(*row9_pool));
    exact_pool = (size_t *)calloc(n, sizeof(*exact_pool));
    if (!control_pool || !row9_pool || !exact_pool) {
        fprintf(stderr, "oom\n");
        free(control_pool);
        free(row9_pool);
        free(exact_pool);
        close(fd);
        return 1;
    }

    control_count = build_pool(KIND_CONTROL, kernel_idx10, kernel_row9, kernel_branch_off,
                               control_pool, n);
    row9_count = build_pool(KIND_ROW9, kernel_idx10, kernel_row9, kernel_branch_off,
                            row9_pool, n);
    exact_count = build_pool(KIND_EXACT, kernel_idx10, kernel_row9, kernel_branch_off,
                             exact_pool, n);
    if (control_count < max_k || row9_count < max_k || exact_count < max_k) {
        fprintf(stderr, "not enough candidates control=%zu row9=%zu exact=%zu need=%zu\n",
                control_count, row9_count, exact_count, max_k);
        free(control_pool);
        free(row9_pool);
        free(exact_pool);
        close(fd);
        return 1;
    }

    printf("device\t%s\n", PAPER_BKBP_DEFAULT_DEVICE);
    printf("victim_pc\t0x%llx\n", (unsigned long long)info.victim_pc);
    printf("target_pc\t0x%llx\n", (unsigned long long)info.target_pc);
    printf("branch_offset_in_line\t%u\n", kernel_branch_off);
    printf("kernel_pc_12_3\t0x%03x\n", kernel_idx10);
    printf("kernel_pc_11_3\t0x%03x\n", kernel_row9);
    printf("self_train_reps\t%d\n", self_train_reps);
    printf("attacker_reps\t%d\n", attacker_reps);
    printf("samples\t%d\n", samples);
    printf("max_k\t%zu\n", max_k);
    print_pool("control", control_pool, max_k, kernel_branch_off);
    print_pool("row9", row9_pool, max_k, kernel_branch_off);
    print_pool("exact", exact_pool, max_k, kernel_branch_off);
    printf("\n");
    printf("kind\tk\tavg_cycles\tdelta_vs_control\tdelta_vs_self\n");

    for (size_t k = 0; k <= max_k; k++) {
        uint64_t sum_self = 0;
        uint64_t sum_control = 0;
        uint64_t sum_row9 = 0;
        uint64_t sum_exact = 0;

        for (int s = 0; s < samples; s++) {
            train_self(fd, (uint64_t)self_train_reps);
            sum_self += probe_once(fd);

            train_self(fd, (uint64_t)self_train_reps);
            if (k)
                run_stub_list(control_pool, k, attacker_reps);
            sum_control += probe_once(fd);

            train_self(fd, (uint64_t)self_train_reps);
            if (k)
                run_stub_list(row9_pool, k, attacker_reps);
            sum_row9 += probe_once(fd);

            train_self(fd, (uint64_t)self_train_reps);
            if (k)
                run_stub_list(exact_pool, k, attacker_reps);
            sum_exact += probe_once(fd);
        }

        {
            const double avg_self = (double)sum_self / (double)samples;
            const double avg_control = (double)sum_control / (double)samples;
            const double avg_row9 = (double)sum_row9 / (double)samples;
            const double avg_exact = (double)sum_exact / (double)samples;

            printf("self\t%zu\t%.6f\t%.6f\t%.6f\n", k, avg_self, avg_self - avg_control, 0.0);
            printf("control\t%zu\t%.6f\t0.000000\t%.6f\n", k, avg_control, avg_control - avg_self);
            printf("row9\t%zu\t%.6f\t%.6f\t%.6f\n", k, avg_row9, avg_row9 - avg_control, avg_row9 - avg_self);
            printf("exact\t%zu\t%.6f\t%.6f\t%.6f\n", k, avg_exact, avg_exact - avg_control, avg_exact - avg_self);
        }
    }

    free(control_pool);
    free(row9_pool);
    free(exact_pool);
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
