#define _GNU_SOURCE

#include "../../paper_btb_kernel_probe_dual.h"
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

enum victim_side {
    VICTIM_A = 0,
    VICTIM_B,
    VICTIM_NR,
};

enum attack_kind {
    ATTACK_SELF = 0,
    ATTACK_CONTROL,
    ATTACK_EXACT_A,
    ATTACK_EXACT_B,
    ATTACK_NR,
};

struct attack_pool {
    const char *name;
    size_t *idxs;
    size_t count;
    unsigned idx10;
};

struct run_case {
    enum victim_side victim;
    enum attack_kind attack;
};

static const char *victim_name(enum victim_side victim)
{
    switch (victim) {
    case VICTIM_A:
        return "A";
    case VICTIM_B:
        return "B";
    case VICTIM_NR:
        break;
    }
    return "?";
}

static const char *attack_name(enum attack_kind attack)
{
    switch (attack) {
    case ATTACK_SELF:
        return "self";
    case ATTACK_CONTROL:
        return "control";
    case ATTACK_EXACT_A:
        return "exactA";
    case ATTACK_EXACT_B:
        return "exactB";
    case ATTACK_NR:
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

static int init_fast_timer(struct timer_ctx *timer)
{
    if (timer_init_preferred(timer, TIMER_RDCYCLE) == 0)
        return 0;
    return timer_init(timer);
}

static void query_info(int fd, struct paper_btkd_info *info)
{
    paper_btkd_info_init(info);
    if (ioctl(fd, PAPER_BTKD_IOC_QUERY_INFO, info) != 0) {
        perror("QUERY_INFO");
        exit(1);
    }
    if (info->status != PAPER_BTKD_STATUS_OK) {
        fprintf(stderr, "QUERY_INFO status=%d\n", info->status);
        exit(1);
    }
}

static void train_self(int fd, enum victim_side victim, uint64_t reps)
{
    struct paper_btkd_req req;

    paper_btkd_req_init(&req,
                        (victim == VICTIM_A) ? PAPER_BTKD_VICTIM_A : PAPER_BTKD_VICTIM_B,
                        reps);
    if (ioctl(fd, PAPER_BTKD_IOC_TRAIN_SELF, &req) != 0) {
        perror("TRAIN_SELF");
        exit(1);
    }
    if (req.status != PAPER_BTKD_STATUS_OK) {
        fprintf(stderr, "TRAIN_SELF status=%d\n", req.status);
        exit(1);
    }
    g_sink += req.sink;
}

static void probe_once(int fd, enum victim_side victim)
{
    struct paper_btkd_req req;

    paper_btkd_req_init(&req,
                        (victim == VICTIM_A) ? PAPER_BTKD_VICTIM_A : PAPER_BTKD_VICTIM_B,
                        1);
    if (ioctl(fd, PAPER_BTKD_IOC_PROBE_ONCE, &req) != 0) {
        perror("PROBE_ONCE");
        exit(1);
    }
    if (req.status != PAPER_BTKD_STATUS_OK) {
        fprintf(stderr, "PROBE_ONCE status=%d\n", req.status);
        exit(1);
    }
    g_sink += req.cycles;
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

static size_t build_pool_control(unsigned avoid_idx10_a,
                                 unsigned avoid_idx10_b,
                                 unsigned avoid_row9,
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
        if (idx10 == avoid_idx10_a || idx10 == avoid_idx10_b)
            continue;
        if ((idx10 & 0x1ffu) == avoid_row9)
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

static void print_pool_preview(const struct attack_pool *pool, size_t k)
{
    printf("pool=%-8s idx10=0x%03x row9=0x%03x count=%zu\n",
           pool->name,
           pool->idx10,
           pool->idx10 & 0x1ffu,
           pool->count);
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

static const struct attack_pool *pool_for_attack(enum attack_kind attack,
                                                 const struct attack_pool *control_pool,
                                                 const struct attack_pool *exact_a_pool,
                                                 const struct attack_pool *exact_b_pool)
{
    switch (attack) {
    case ATTACK_SELF:
        return NULL;
    case ATTACK_CONTROL:
        return control_pool;
    case ATTACK_EXACT_A:
        return exact_a_pool;
    case ATTACK_EXACT_B:
        return exact_b_pool;
    case ATTACK_NR:
        break;
    }
    return NULL;
}

static uint64_t run_case_block(int fd,
                               const struct timer_ctx *timer,
                               enum victim_side victim,
                               enum attack_kind attack,
                               const struct attack_pool *control_pool,
                               const struct attack_pool *exact_a_pool,
                               const struct attack_pool *exact_b_pool,
                               int self_train_reps,
                               int attacker_reps,
                               int samples)
{
    const struct attack_pool *pool = pool_for_attack(attack,
                                                     control_pool,
                                                     exact_a_pool,
                                                     exact_b_pool);
    uint64_t total_ticks = 0;

    for (int s = 0; s < samples; s++) {
        uint64_t t0;
        uint64_t t1;

        train_self(fd, victim, (uint64_t)self_train_reps);
        if (pool)
            run_stub_list(pool->idxs, pool->count, attacker_reps);
        t0 = timer_read(timer);
        probe_once(fd, victim);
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
    struct paper_btkd_info info;
    struct timer_ctx timer;
    uintptr_t victim_pc_a;
    uintptr_t victim_pc_b;
    unsigned idx10_a;
    unsigned idx10_b;
    unsigned row9_a;
    unsigned row9_b;
    unsigned low3_a;
    unsigned low3_b;
    struct attack_pool control_pool = { .name = "control" };
    struct attack_pool exact_a_pool = { .name = "exactA" };
    struct attack_pool exact_b_pool = { .name = "exactB" };
    struct run_case cases[] = {
        { VICTIM_A, ATTACK_SELF },
        { VICTIM_A, ATTACK_CONTROL },
        { VICTIM_A, ATTACK_EXACT_A },
        { VICTIM_A, ATTACK_EXACT_B },
        { VICTIM_B, ATTACK_SELF },
        { VICTIM_B, ATTACK_CONTROL },
        { VICTIM_B, ATTACK_EXACT_A },
        { VICTIM_B, ATTACK_EXACT_B },
    };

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

    control_pool.idxs = (size_t *)calloc(n, sizeof(size_t));
    exact_a_pool.idxs = (size_t *)calloc(n, sizeof(size_t));
    exact_b_pool.idxs = (size_t *)calloc(n, sizeof(size_t));
    if (!control_pool.idxs || !exact_a_pool.idxs || !exact_b_pool.idxs) {
        fprintf(stderr, "oom\n");
        return 1;
    }

    if (init_fast_timer(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }

    fd = open(PAPER_BTKD_DEFAULT_DEVICE, O_RDWR);
    if (fd < 0) {
        perror("open dual kernel probe device");
        return 1;
    }

    query_info(fd, &info);
    victim_pc_a = (uintptr_t)info.victim_a_pc;
    victim_pc_b = (uintptr_t)info.victim_b_pc;
    idx10_a = src_idx10(victim_pc_a);
    idx10_b = src_idx10(victim_pc_b);
    row9_a = src_row9(victim_pc_a);
    row9_b = src_row9(victim_pc_b);
    low3_a = src_low3(victim_pc_a);
    low3_b = src_low3(victim_pc_b);

    control_pool.count = build_pool_control(idx10_a,
                                            idx10_b,
                                            row9_a,
                                            control_pool.idxs,
                                            n,
                                            &control_pool.idx10);
    exact_a_pool.idx10 = idx10_a;
    exact_a_pool.count = build_pool_fixed_idx10(exact_a_pool.idx10,
                                                exact_a_pool.idxs,
                                                n);
    exact_b_pool.idx10 = idx10_b;
    exact_b_pool.count = build_pool_fixed_idx10(exact_b_pool.idx10,
                                                exact_b_pool.idxs,
                                                n);

    if (control_pool.count < k || exact_a_pool.count < k || exact_b_pool.count < k) {
        fprintf(stderr,
                "insufficient pools: control=%zu exactA=%zu exactB=%zu need=%zu\n",
                control_pool.count,
                exact_a_pool.count,
                exact_b_pool.count,
                k);
        return 1;
    }

    control_pool.count = k;
    exact_a_pool.count = k;
    exact_b_pool.count = k;

    printf("timer=%s samples=%d reps=%d k=%zu self_train_reps=%d attacker_reps=%d user_branch_off=%u\n",
           timer.name,
           samples,
           reps,
           k,
           self_train_reps,
           attacker_reps,
           k_user_stub_branch_off);
    printf("victimA_pc=0x%llx idx10=0x%03x row9=0x%03x low3=%u branch_off=%llu\n",
           (unsigned long long)victim_pc_a,
           idx10_a,
           row9_a,
           low3_a,
           (unsigned long long)info.branch_offset_a);
    printf("victimB_pc=0x%llx idx10=0x%03x row9=0x%03x low3=%u branch_off=%llu\n",
           (unsigned long long)victim_pc_b,
           idx10_b,
           row9_b,
           low3_b,
           (unsigned long long)info.branch_offset_b);
    printf("delta_victim_pc=0x%llx\n",
           (unsigned long long)(victim_pc_b - victim_pc_a));
    printf("relation: same_row9=%s diff_idx10=%s same_low3=%s\n",
           (row9_a == row9_b) ? "yes" : "no",
           (idx10_a != idx10_b) ? "yes" : "no",
           (low3_a == low3_b) ? "yes" : "no");

    print_pool_preview(&control_pool, k);
    print_pool_preview(&exact_a_pool, k);
    print_pool_preview(&exact_b_pool, k);

    printf("rep\tvictim\tattack\tprobe_total_ticks\tprobe_avg_ticks\n");
    for (int rep = 1; rep <= reps; rep++) {
        for (size_t j = 0; j < sizeof(cases) / sizeof(cases[0]); j++) {
            const size_t idx = (j + (size_t)(rep % 8)) % (sizeof(cases) / sizeof(cases[0]));
            const struct run_case rc = cases[idx];
            const uint64_t total_ticks = run_case_block(fd,
                                                        &timer,
                                                        rc.victim,
                                                        rc.attack,
                                                        &control_pool,
                                                        &exact_a_pool,
                                                        &exact_b_pool,
                                                        self_train_reps,
                                                        attacker_reps,
                                                        samples);
            printf("%d\t%s\t%s\t%llu\t%.6f\n",
                   rep,
                   victim_name(rc.victim),
                   attack_name(rc.attack),
                   (unsigned long long)total_ticks,
                   (double)total_ticks / (double)samples);
            fflush(stdout);
        }
    }

    close(fd);
    timer_close(&timer);
    free(control_pool.idxs);
    free(exact_a_pool.idxs);
    free(exact_b_pool.idxs);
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
