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

static uint64_t read_kernel_text_base(void)
{
    const char *path = "/sys/module/paper_user_kernel_page_bridge/sections/.text";
    FILE *fp = fopen(path, "r");
    unsigned long long v = 0;

    if (!fp) {
        perror("fopen kernel .text");
        exit(1);
    }
    if (fscanf(fp, "%llx", &v) != 1) {
        fprintf(stderr, "failed to parse %s\n", path);
        fclose(fp);
        exit(1);
    }
    fclose(fp);
    return (uint64_t)v;
}

static size_t build_pool(enum attack_mode mode,
                         unsigned kernel_idx10,
                         unsigned kernel_row9,
                         size_t *out,
                         size_t limit)
{
    const size_t n = (size_t)btb_slot_stub_count;
    size_t count = 0;

    for (size_t i = 0; i < n && count < limit; i++) {
        const unsigned idx10 = stub_idx10(i);
        const unsigned row9 = stub_row9(i);

        switch (mode) {
        case MODE_SELF:
            break;
        case MODE_CONTROL:
            if (row9 == kernel_row9)
                continue;
            out[count++] = i;
            break;
        case MODE_ROW9:
            if (row9 != kernel_row9 || idx10 == kernel_idx10)
                continue;
            out[count++] = i;
            break;
        case MODE_EXACT:
            if (idx10 != kernel_idx10)
                continue;
            out[count++] = i;
            break;
        }
    }

    return count;
}

static void print_selected(const size_t *idxs, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        fprintf(stderr,
                "selected[%zu]: idx=%zu src_pc=0x%llx pc_12_3=0x%03x pc_11_3=0x%03x low3=%u\n",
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
    const uint64_t kernel_branch_off = 0x620ull;
    enum attack_mode mode = MODE_SELF;
    int self_train_reps = 4;
    int attacker_reps = 32;
    int samples = 600;
    int batch_rounds = 16;
    size_t k = 1;
    int fd = -1;
    long page_sz_long;
    size_t page_sz;
    void *page = MAP_FAILED;
    uint64_t kernel_text;
    uint64_t kernel_pc;
    unsigned kernel_idx10;
    unsigned kernel_row9;
    size_t *pool;
    size_t pool_count;
    uint64_t total_ticks = 0;

    if (argc > 1)
        mode = parse_mode(argv[1]);
    if (argc > 2)
        self_train_reps = atoi(argv[2]);
    if (argc > 3)
        attacker_reps = atoi(argv[3]);
    if (argc > 4)
        samples = atoi(argv[4]);
    if (argc > 5)
        batch_rounds = atoi(argv[5]);
    if (argc > 6)
        k = (size_t)strtoull(argv[6], NULL, 0);

    if (n < 512 || self_train_reps <= 0 || attacker_reps <= 0 ||
        samples <= 0 || batch_rounds <= 0 || k == 0) {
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

    kernel_text = read_kernel_text_base();
    kernel_pc = kernel_text + kernel_branch_off;
    kernel_idx10 = (unsigned)((kernel_pc >> 3) & 0x3ffu);
    kernel_row9 = (unsigned)((kernel_pc >> 3) & 0x1ffu);

    pool = (size_t *)calloc(n, sizeof(*pool));
    if (!pool) {
        fprintf(stderr, "oom\n");
        munmap(page, page_sz);
        close(fd);
        timer_close(&timer);
        return 1;
    }

    if (mode == MODE_SELF) {
        pool_count = 0;
    } else {
        pool_count = build_pool(mode, kernel_idx10, kernel_row9, pool, n);
        if (pool_count < k) {
            fprintf(stderr, "not enough candidates for mode=%s: have=%zu need=%zu\n",
                    mode_name(mode), pool_count, k);
            free(pool);
            munmap(page, page_sz);
            close(fd);
            timer_close(&timer);
            return 1;
        }
    }

    fprintf(stderr,
            "mode=%s kernel_text=0x%llx kernel_pc=0x%llx idx10=0x%03x row9=0x%03x samples=%d batch_rounds=%d k=%zu\n",
            mode_name(mode),
            (unsigned long long)kernel_text,
            (unsigned long long)kernel_pc,
            kernel_idx10,
            kernel_row9,
            samples,
            batch_rounds,
            k);
    if (mode != MODE_SELF)
        print_selected(pool, k);

    for (int s = 0; s < samples; s++) {
        uint64_t t0;

        train_kernel_query(fd, page, page_sz, self_train_reps);
        if (mode != MODE_SELF)
            run_stub_list(pool, k, attacker_reps);
        t0 = timer_read(&timer);
        if (do_query_once(fd, page, page_sz) != 0) {
            perror("kernel probe query");
            free(pool);
            munmap(page, page_sz);
            close(fd);
            timer_close(&timer);
            return 1;
        }
        total_ticks += timer_read(&timer) - t0;

        for (int r = 1; r < batch_rounds; r++) {
            train_kernel_query(fd, page, page_sz, self_train_reps);
            if (mode != MODE_SELF)
                run_stub_list(pool, k, attacker_reps);
            t0 = timer_read(&timer);
            if (do_query_once(fd, page, page_sz) != 0) {
                perror("kernel probe query");
                free(pool);
                munmap(page, page_sz);
                close(fd);
                timer_close(&timer);
                return 1;
            }
            total_ticks += timer_read(&timer) - t0;
        }
    }

    printf("mode=%s total_ticks=%llu avg_ticks_per_probe=%.6f samples=%d batch_rounds=%d k=%zu\n",
           mode_name(mode),
           (unsigned long long)total_ticks,
           (double)total_ticks / (double)(samples * batch_rounds),
           samples,
           batch_rounds,
           k);

    free(pool);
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
