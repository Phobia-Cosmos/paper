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

struct result_row {
    size_t idx;
    uintptr_t src_pc;
    unsigned idx10;
    unsigned row9;
    double base_avg;
    double attack_avg;
    double delta;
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

static void run_stub_reps(size_t idx, int reps)
{
    uint64_t x = 1;

    x = btb_slot_repeat_table[idx](x, (uint64_t)reps);
    g_sink += x;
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
                                        size_t attacker_idx,
                                        int use_attacker,
                                        int self_train_reps,
                                        int attacker_reps,
                                        int batch_rounds)
{
    uint64_t total = 0;

    for (int r = 0; r < batch_rounds; r++) {
        uint64_t t0;

        train_kernel_query(fd, page, page_sz, self_train_reps);
        if (use_attacker)
            run_stub_reps(attacker_idx, attacker_reps);
        t0 = timer_read(timer);
        if (do_query_once(fd, page, page_sz) != 0) {
            perror("kernel probe query");
            exit(1);
        }
        total += timer_read(timer) - t0;
    }

    return total;
}

static int cmp_delta_desc(const void *a, const void *b)
{
    const struct result_row *ra = (const struct result_row *)a;
    const struct result_row *rb = (const struct result_row *)b;

    if (ra->delta < rb->delta)
        return 1;
    if (ra->delta > rb->delta)
        return -1;
    if (ra->idx > rb->idx)
        return 1;
    if (ra->idx < rb->idx)
        return -1;
    return 0;
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    const size_t n = (size_t)btb_slot_stub_count;
    int fd = -1;
    long page_sz_long;
    size_t page_sz;
    void *page = MAP_FAILED;
    int self_train_reps = 4;
    int attacker_reps = 32;
    int samples = 24;
    int batch_rounds = 8;
    unsigned seen[1024] = {0};
    size_t *class_reps;
    size_t class_count = 0;
    struct result_row *rows;
    struct result_row *sorted;

    if (argc > 1)
        self_train_reps = atoi(argv[1]);
    if (argc > 2)
        attacker_reps = atoi(argv[2]);
    if (argc > 3)
        samples = atoi(argv[3]);
    if (argc > 4)
        batch_rounds = atoi(argv[4]);

    if (n < 512 || self_train_reps <= 0 || attacker_reps <= 0 ||
        samples <= 0 || batch_rounds <= 0) {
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

    class_reps = (size_t *)calloc(128, sizeof(*class_reps));
    rows = (struct result_row *)calloc(128, sizeof(*rows));
    sorted = (struct result_row *)calloc(128, sizeof(*sorted));
    if (!class_reps || !rows || !sorted) {
        fprintf(stderr, "oom\n");
        free(class_reps);
        free(rows);
        free(sorted);
        munmap(page, page_sz);
        close(fd);
        timer_close(&timer);
        return 1;
    }

    for (size_t i = 0; i < n; i++) {
        const unsigned idx10 = stub_idx10(i);
        if (!seen[idx10]) {
            seen[idx10] = 1;
            class_reps[class_count++] = i;
        }
    }

    printf("timer\t%s\n", timer.name);
    printf("bridge_device\t%s\n", PAPER_UKPB_DEFAULT_DEVICE);
    printf("slot_stub_count\t%zu\n", n);
    printf("class_count\t%zu\n", class_count);
    printf("self_train_reps\t%d\n", self_train_reps);
    printf("attacker_reps\t%d\n", attacker_reps);
    printf("samples\t%d\n", samples);
    printf("batch_rounds\t%d\n", batch_rounds);
    printf("idx\tsrc_pc\tpc_12_3\tpc_11_3\tbase_avg\tattack_avg\tdelta\n");

    for (size_t c = 0; c < class_count; c++) {
        const size_t idx = class_reps[c];
        uint64_t total_base = 0;
        uint64_t total_attack = 0;

        run_stub_reps(idx, 4);

        for (int s = 0; s < samples; s++) {
            if ((s & 1) == 0) {
                total_base += run_probe_episode_batch(&timer,
                                                      fd,
                                                      page,
                                                      page_sz,
                                                      idx,
                                                      0,
                                                      self_train_reps,
                                                      attacker_reps,
                                                      batch_rounds);
                total_attack += run_probe_episode_batch(&timer,
                                                        fd,
                                                        page,
                                                        page_sz,
                                                        idx,
                                                        1,
                                                        self_train_reps,
                                                        attacker_reps,
                                                        batch_rounds);
            } else {
                total_attack += run_probe_episode_batch(&timer,
                                                        fd,
                                                        page,
                                                        page_sz,
                                                        idx,
                                                        1,
                                                        self_train_reps,
                                                        attacker_reps,
                                                        batch_rounds);
                total_base += run_probe_episode_batch(&timer,
                                                      fd,
                                                      page,
                                                      page_sz,
                                                      idx,
                                                      0,
                                                      self_train_reps,
                                                      attacker_reps,
                                                      batch_rounds);
            }
        }

        rows[c].idx = idx;
        rows[c].src_pc = stub_src_pc(idx);
        rows[c].idx10 = stub_idx10(idx);
        rows[c].row9 = stub_row9(idx);
        rows[c].base_avg = (double)total_base / (double)samples;
        rows[c].attack_avg = (double)total_attack / (double)samples;
        rows[c].delta = rows[c].attack_avg - rows[c].base_avg;

        printf("%zu\t0x%llx\t0x%03x\t0x%03x\t%.6f\t%.6f\t%.6f\n",
               rows[c].idx,
               (unsigned long long)rows[c].src_pc,
               rows[c].idx10,
               rows[c].row9,
               rows[c].base_avg,
               rows[c].attack_avg,
               rows[c].delta);
    }

    memcpy(sorted, rows, class_count * sizeof(*sorted));
    qsort(sorted, class_count, sizeof(*sorted), cmp_delta_desc);

    printf("\nTop delta candidates\n");
    printf("rank\tidx\tsrc_pc\tpc_12_3\tpc_11_3\tdelta\n");
    for (size_t i = 0; i < class_count && i < 16; i++) {
        printf("%zu\t%zu\t0x%llx\t0x%03x\t0x%03x\t%.6f\n",
               i,
               sorted[i].idx,
               (unsigned long long)sorted[i].src_pc,
               sorted[i].idx10,
               sorted[i].row9,
               sorted[i].delta);
    }

    free(class_reps);
    free(rows);
    free(sorted);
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
