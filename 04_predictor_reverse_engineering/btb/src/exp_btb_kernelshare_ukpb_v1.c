#define _GNU_SOURCE

#include "../../paper_user_kernel_page_bridge.h"
#include "timer_backend.h"

#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>

#ifdef __riscv

typedef uint64_t (*btb_slot_repeat_fn)(uint64_t, uint64_t);

extern const uint64_t btb_slot_stub_count;
extern void *btb_slot_stub_table[];
extern btb_slot_repeat_fn btb_slot_repeat_table[];

static volatile uint64_t g_sink;

struct candidate {
    size_t idx;
    uintptr_t src_pc;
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

static inline uintptr_t stub_src_pc(size_t idx)
{
    return (uintptr_t)btb_slot_stub_table[idx] + 32u;
}

static inline unsigned stub_idx10(size_t idx)
{
    return (unsigned)((stub_src_pc(idx) >> 3) & 0x3ffu);
}

static inline unsigned stub_row9(size_t idx)
{
    return (unsigned)((stub_src_pc(idx) >> 3) & 0x1ffu);
}

static inline unsigned stub_low3(size_t idx)
{
    return (unsigned)(stub_src_pc(idx) & 0x7u);
}

static void warm_stub(size_t idx)
{
    uint64_t x = 1;

    x = btb_slot_repeat_table[idx](x, 4);
    g_sink += x;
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

static int do_query_once(int fd, void *page, size_t page_sz)
{
    struct paper_ukpb_req req;

    paper_ukpb_req_init(&req, (uint64_t)(uintptr_t)page, (uint64_t)page_sz);
    if (ioctl(fd, PAPER_UKPB_IOC_QUERY_USER_PAGE, &req) != 0)
        return -1;
    if (req.status != PAPER_UKPB_STATUS_OK) {
        errno = EPROTO;
        return -1;
    }
    return 0;
}

static void train_kernel_query(int fd, void *page, size_t page_sz, int reps)
{
    for (int i = 0; i < reps; i++) {
        if (do_query_once(fd, page, page_sz) != 0) {
            perror("kernel train query");
            exit(1);
        }
    }
}

static uint64_t run_probe_episode_batch(const struct timer_ctx *timer,
                                        int fd,
                                        void *page,
                                        size_t page_sz,
                                        const size_t *attackers,
                                        size_t attacker_count,
                                        int self_train_reps,
                                        int attacker_reps,
                                        int batch_rounds)
{
    uint64_t total = 0;

    for (int r = 0; r < batch_rounds; r++) {
        uint64_t t0;

        train_kernel_query(fd, page, page_sz, self_train_reps);
        run_stub_list(attackers, attacker_count, attacker_reps);
        t0 = timer_read(timer);
        if (do_query_once(fd, page, page_sz) != 0) {
            perror("kernel probe query");
            exit(1);
        }
        total += timer_read(timer) - t0;
    }

    return total;
}

static size_t build_exact_idx_pool(unsigned target_idx10, size_t *out, size_t limit)
{
    const size_t n = (size_t)btb_slot_stub_count;
    size_t count = 0;

    for (size_t i = 0; i < n && count < limit; i++) {
        if (stub_idx10(i) == target_idx10)
            out[count++] = i;
    }
    return count;
}

static int idx_in_list(const size_t *idxs, size_t count, size_t idx)
{
    for (size_t i = 0; i < count; i++) {
        if (idxs[i] == idx)
            return 1;
    }
    return 0;
}

static size_t build_control_pool(unsigned blocked_row9,
                                 const size_t *blocked0,
                                 size_t blocked0_count,
                                 const size_t *blocked1,
                                 size_t blocked1_count,
                                 size_t *out,
                                 size_t limit)
{
    const size_t n = (size_t)btb_slot_stub_count;
    size_t count = 0;

    for (size_t i = 0; i < n && count < limit; i++) {
        if (stub_row9(i) == blocked_row9)
            continue;
        if (idx_in_list(blocked0, blocked0_count, i))
            continue;
        if (idx_in_list(blocked1, blocked1_count, i))
            continue;
        out[count++] = i;
    }
    return count;
}

static void print_pool(const char *tag, const size_t *idxs, size_t count)
{
    printf("%s_count\t%zu\n", tag, count);
    for (size_t i = 0; i < count; i++) {
        printf("%s[%zu]\tidx=%zu\tsrc_pc=0x%llx\tpc_12_3=0x%03x\tpc_11_3=0x%03x\tpc_low3=%u\n",
               tag,
               i,
               idxs[i],
               (unsigned long long)stub_src_pc(idxs[i]),
               stub_idx10(idxs[i]),
               stub_row9(idxs[i]),
               stub_low3(idxs[i]));
    }
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    const size_t n = (size_t)btb_slot_stub_count;
    const unsigned kernel_query_jump_offset = 0x620u;
    const unsigned kernel_query_row9 = (kernel_query_jump_offset >> 3) & 0x1ffu;
    const unsigned kernel_query_idx_h0 = kernel_query_row9;
    const unsigned kernel_query_idx_h1 = kernel_query_row9 | 0x200u;
    int fd = -1;
    long page_sz_long;
    size_t page_sz;
    void *page = MAP_FAILED;
    int self_train_reps = 32;
    int attacker_reps = 32;
    int samples = 200;
    int batch_rounds = 16;
    size_t max_k = 4;
    size_t *pool_h0;
    size_t *pool_h1;
    size_t *pool_control;
    size_t h0_count;
    size_t h1_count;
    size_t control_count;

    if (argc > 1)
        self_train_reps = atoi(argv[1]);
    if (argc > 2)
        attacker_reps = atoi(argv[2]);
    if (argc > 3)
        samples = atoi(argv[3]);
    if (argc > 4)
        batch_rounds = atoi(argv[4]);
    if (argc > 5)
        max_k = (size_t)strtoull(argv[5], NULL, 0);

    if (n < 512 || self_train_reps <= 0 || attacker_reps <= 0 ||
        samples <= 0 || batch_rounds <= 0 || max_k == 0) {
        fprintf(stderr, "invalid arguments or too few stubs\n");
        return 1;
    }

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if (timer_init_preferred(&timer, TIMER_RDCYCLE) != 0 && timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }

    fd = open(PAPER_UKPB_DEFAULT_DEVICE, O_RDWR);
    if (fd < 0) {
        perror("open bridge device");
        timer_close(&timer);
        return 1;
    }

    page_sz_long = sysconf(_SC_PAGESIZE);
    if (page_sz_long <= 0) {
        perror("sysconf(_SC_PAGESIZE)");
        close(fd);
        timer_close(&timer);
        return 1;
    }
    page_sz = (size_t)page_sz_long;

    page = mmap(NULL, page_sz, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (page == MAP_FAILED) {
        perror("mmap page");
        close(fd);
        timer_close(&timer);
        return 1;
    }
    memset(page, 0x11, page_sz);

    if (do_query_once(fd, page, page_sz) != 0) {
        perror("warmup query");
        munmap(page, page_sz);
        close(fd);
        timer_close(&timer);
        return 1;
    }

    pool_h0 = (size_t *)calloc(n, sizeof(*pool_h0));
    pool_h1 = (size_t *)calloc(n, sizeof(*pool_h1));
    pool_control = (size_t *)calloc(n, sizeof(*pool_control));
    if (!pool_h0 || !pool_h1 || !pool_control) {
        fprintf(stderr, "oom\n");
        free(pool_h0);
        free(pool_h1);
        free(pool_control);
        munmap(page, page_sz);
        close(fd);
        timer_close(&timer);
        return 1;
    }

    h0_count = build_exact_idx_pool(kernel_query_idx_h0, pool_h0, n);
    h1_count = build_exact_idx_pool(kernel_query_idx_h1, pool_h1, n);
    control_count = build_control_pool(kernel_query_row9,
                                       pool_h0, h0_count,
                                       pool_h1, h1_count,
                                       pool_control, n);
    if (h0_count < max_k || h1_count < max_k || control_count < max_k) {
        fprintf(stderr, "not enough candidates: h0=%zu h1=%zu control=%zu need=%zu\n",
                h0_count, h1_count, control_count, max_k);
        free(pool_h0);
        free(pool_h1);
        free(pool_control);
        munmap(page, page_sz);
        close(fd);
        timer_close(&timer);
        return 1;
    }

    warm_stub(pool_h0[0]);
    warm_stub(pool_h1[0]);
    warm_stub(pool_control[0]);

    printf("timer\t%s\n", timer.name);
    printf("bridge_device\t%s\n", PAPER_UKPB_DEFAULT_DEVICE);
    printf("slot_stub_count\t%zu\n", n);
    printf("kernel_victim_branch\tukpb_ioctl: j 0x570 at module offset 0x%03x\n", kernel_query_jump_offset);
    printf("kernel_victim_row9\t0x%03x\n", kernel_query_row9);
    printf("kernel_victim_idx_h0\t0x%03x\n", kernel_query_idx_h0);
    printf("kernel_victim_idx_h1\t0x%03x\n", kernel_query_idx_h1);
    printf("self_train_reps\t%d\n", self_train_reps);
    printf("attacker_reps\t%d\n", attacker_reps);
    printf("samples\t%d\n", samples);
    printf("batch_rounds\t%d\n", batch_rounds);
    printf("max_k\t%zu\n", max_k);
    print_pool("hyp0_exact_idx", pool_h0, max_k);
    print_pool("hyp1_exact_idx", pool_h1, max_k);
    print_pool("control", pool_control, max_k);
    printf("\n");
    printf("k\tcontrol_avg\thyp0_avg\thyp1_avg\thyp0_minus_control\thyp1_minus_control\thyp0_minus_hyp1\thyp0_minus_control_per_round\thyp1_minus_control_per_round\n");

    for (size_t k = 0; k <= max_k; k++) {
        uint64_t total_control = 0;
        uint64_t total_h0 = 0;
        uint64_t total_h1 = 0;

        for (int s = 0; s < samples; s++) {
            switch (s % 3) {
            case 0:
                total_control += run_probe_episode_batch(&timer,
                                                         fd,
                                                         page,
                                                         page_sz,
                                                         pool_control,
                                                         k,
                                                         self_train_reps,
                                                         attacker_reps,
                                                         batch_rounds);
                total_h0 += run_probe_episode_batch(&timer,
                                                    fd,
                                                    page,
                                                    page_sz,
                                                    pool_h0,
                                                    k,
                                                    self_train_reps,
                                                    attacker_reps,
                                                    batch_rounds);
                total_h1 += run_probe_episode_batch(&timer,
                                                    fd,
                                                    page,
                                                    page_sz,
                                                    pool_h1,
                                                    k,
                                                    self_train_reps,
                                                    attacker_reps,
                                                    batch_rounds);
                break;
            case 1:
                total_h0 += run_probe_episode_batch(&timer,
                                                    fd,
                                                    page,
                                                    page_sz,
                                                    pool_h0,
                                                    k,
                                                    self_train_reps,
                                                    attacker_reps,
                                                    batch_rounds);
                total_h1 += run_probe_episode_batch(&timer,
                                                    fd,
                                                    page,
                                                    page_sz,
                                                    pool_h1,
                                                    k,
                                                    self_train_reps,
                                                    attacker_reps,
                                                    batch_rounds);
                total_control += run_probe_episode_batch(&timer,
                                                         fd,
                                                         page,
                                                         page_sz,
                                                         pool_control,
                                                         k,
                                                         self_train_reps,
                                                         attacker_reps,
                                                         batch_rounds);
                break;
            default:
                total_h1 += run_probe_episode_batch(&timer,
                                                    fd,
                                                    page,
                                                    page_sz,
                                                    pool_h1,
                                                    k,
                                                    self_train_reps,
                                                    attacker_reps,
                                                    batch_rounds);
                total_control += run_probe_episode_batch(&timer,
                                                         fd,
                                                         page,
                                                         page_sz,
                                                         pool_control,
                                                         k,
                                                         self_train_reps,
                                                         attacker_reps,
                                                         batch_rounds);
                total_h0 += run_probe_episode_batch(&timer,
                                                    fd,
                                                    page,
                                                    page_sz,
                                                    pool_h0,
                                                    k,
                                                    self_train_reps,
                                                    attacker_reps,
                                                    batch_rounds);
                break;
            }
        }

        {
            const double control_avg = (double)total_control / (double)samples;
            const double h0_avg = (double)total_h0 / (double)samples;
            const double h1_avg = (double)total_h1 / (double)samples;

            printf("%zu\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\n",
                   k,
                   control_avg,
                   h0_avg,
                   h1_avg,
                   h0_avg - control_avg,
                   h1_avg - control_avg,
                   h0_avg - h1_avg,
                   (h0_avg - control_avg) / (double)batch_rounds,
                   (h1_avg - control_avg) / (double)batch_rounds);
        }
    }

    free(pool_h0);
    free(pool_h1);
    free(pool_control);
    munmap(page, page_sz);
    close(fd);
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
