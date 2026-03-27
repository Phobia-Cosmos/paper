#define _GNU_SOURCE

#include "cache_ops_abi.h"
#include "timer_backend.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <setjmp.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define ICACHE_LINE_BYTES   64u
#define ICACHE_SETS         512u
#define ICACHE_SET_SPAN     (ICACHE_LINE_BYTES * ICACHE_SETS)  /* 32 KB */
#define SV39_TASK_SIZE      (1ULL << 38)                       /* 256 GiB */
#define PRIME_LINE_COUNT    2
#define TARGET_SLOT_COUNT   3

/*
 * Witness variant note
 * --------------------
 * This file is a copy of exp_icache_target_states_pp.c.
 * The original file is intentionally left unchanged.
 * New logic added for this variant is marked with:
 *   [NEW WITNESS CODE BLOCK N BEGIN]
 *   [NEW WITNESS CODE BLOCK N END]
 */

enum target_state {
    TARGET_UNMAPPED = 0,
    TARGET_MAPPED_NX,
    TARGET_MAPPED_X,
};

struct target_slot {
    enum target_state state;
    const char *name;
    uint8_t *slot_base;
    uint8_t *page_base;
    uint8_t *target;
};

struct probe_bundle {
    uint8_t *region;
    size_t region_len;
    unsigned target_idx;
    unsigned ctrl_idx;
    uint8_t *conf_lines[PRIME_LINE_COUNT];
    uint8_t *ctrl_lines[PRIME_LINE_COUNT];
};

struct exp_ctx {
    size_t page_sz;
    size_t target_window_len;
    uint8_t *target_window;
    struct target_slot slots[TARGET_SLOT_COUNT];
    struct probe_bundle pp;
    int cache_fd;
    struct timer_ctx timer;
};

struct stats {
    uint64_t min;
    uint64_t p50;
    uint64_t p90;
    uint64_t max;
    long double mean;
};

struct direct_result {
    int rc;
    int sig;
    int si_code;
    uintptr_t fault_addr;
};

struct direct_summary {
    struct stats st;
    int returned;
    int segv_maperr;
    int segv_accerr;
    int sigill;
    int other_fault;
};

static sigjmp_buf g_jmpbuf;
static volatile sig_atomic_t g_last_sig;
static volatile sig_atomic_t g_last_si_code;
static volatile uintptr_t g_last_si_addr;

static unsigned icache_index(uintptr_t addr)
{
    return (unsigned)((addr >> 6) & (ICACHE_SETS - 1u));
}

static unsigned icache_offset(uintptr_t addr)
{
    return (unsigned)(addr & (ICACHE_LINE_BYTES - 1u));
}

static const char *state_name(enum target_state state)
{
    switch (state) {
    case TARGET_UNMAPPED:
        return "unmapped";
    case TARGET_MAPPED_NX:
        return "mapped+NX";
    case TARGET_MAPPED_X:
        return "mapped+X";
    default:
        return "unknown";
    }
}

static const char *segv_code_name(int code)
{
    switch (code) {
    case SEGV_MAPERR:
        return "SEGV_MAPERR";
    case SEGV_ACCERR:
        return "SEGV_ACCERR";
    default:
        return "SEGV_OTHER";
    }
}

static bool is_in_sv39_user_range(uintptr_t addr)
{
    return addr < SV39_TASK_SIZE;
}

static int open_cache_ops(void)
{
    const int fd = open("/dev/cache_ops", O_RDWR);
    if (fd < 0)
        return -1;
    return fd;
}

static void flush_icache_all(const struct exp_ctx *ctx)
{
    if (ctx->cache_fd >= 0)
        (void)ioctl(ctx->cache_fd, CACHE_OP_ICACHE_IALL, 0);
#ifdef __riscv
    asm volatile("fence.i" ::: "memory");
#endif
}

static void dump_line_words(const char *name, const uint8_t *line)
{
    const uint32_t *p = (const uint32_t *)line;
    const size_t words = ICACHE_LINE_BYTES / sizeof(uint32_t);

    printf("  %s words:", name);
    for (size_t i = 0; i < words; i++) {
        if ((i % 4u) == 0)
            printf("\n    ");
        printf("w[%02zu]=0x%08" PRIx32 "  ", i, p[i]);
    }
    printf("\n");
}

static void fault_handler(int sig, siginfo_t *si, void *ctx)
{
    (void)ctx;
    g_last_sig = sig;
    g_last_si_code = si ? si->si_code : 0;
    g_last_si_addr = si ? (uintptr_t)si->si_addr : 0;
    siglongjmp(g_jmpbuf, 1);
}

static void install_fault_handlers(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = fault_handler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGSEGV, &sa, NULL) != 0 ||
        sigaction(SIGILL, &sa, NULL) != 0 ||
        sigaction(SIGBUS, &sa, NULL) != 0) {
        perror("sigaction");
        exit(1);
    }
}

static void write_riscv_ret_line(void *line_addr)
{
    uint32_t *p = (uint32_t *)line_addr;
    size_t words = ICACHE_LINE_BYTES / sizeof(uint32_t);

    for (size_t i = 0; i + 1 < words; i++)
        p[i] = 0x00000013u;   /* nop */
    p[words - 1] = 0x00008067u; /* ret */
}

static void dump_maps_line(void *addr)
{
    FILE *fp;
    char line[512];
    uintptr_t target = (uintptr_t)addr;
    int found = 0;

    fp = fopen("/proc/self/maps", "r");
    if (!fp) {
        perror("fopen(/proc/self/maps)");
        return;
    }

    while (fgets(line, sizeof(line), fp)) {
        unsigned long start, end;
        char perms[8];

        if (sscanf(line, "%lx-%lx %7s", &start, &end, perms) == 3) {
            if (target >= (uintptr_t)start && target < (uintptr_t)end) {
                printf("  maps   : %s", line);
                found = 1;
                break;
            }
        }
    }

    if (!found)
        printf("  maps   : <no mapping covers %p>\n", addr);

    fclose(fp);
}

static void dump_mincore_state(void *page_base, size_t page_sz)
{
    unsigned char vec = 0;
    int rc = mincore(page_base, page_sz, &vec);

    if (rc == 0)
        printf("  mincore: resident=%u\n", vec & 1u);
    else
        printf("  mincore: errno=%d (%s)\n", errno, strerror(errno));
}

static unsigned offset_for_index(uintptr_t base, unsigned desired_idx)
{
    const unsigned base_idx = icache_index(base);
    const unsigned delta = (desired_idx - base_idx) & (ICACHE_SETS - 1u);
    return delta * ICACHE_LINE_BYTES;
}

static int setup_target_window(struct exp_ctx *ctx)
{
    const size_t slot_span = ICACHE_SET_SPAN;
    uint8_t *win;
    uint8_t *page_x;
    uint8_t *page_nx;
    uint8_t *page_um;

    ctx->target_window_len = slot_span * TARGET_SLOT_COUNT;
    win = mmap(NULL, ctx->target_window_len, PROT_NONE,
               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (win == MAP_FAILED) {
        perror("mmap target_window");
        return -1;
    }
    ctx->target_window = win;

    page_x = win + 0 * slot_span;
    page_nx = win + 1 * slot_span;
    page_um = win + 2 * slot_span;

    if (mmap(page_x, ctx->page_sz, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) {
        perror("mmap page_x");
        return -1;
    }
    if (mmap(page_nx, ctx->page_sz, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) {
        perror("mmap page_nx");
        return -1;
    }

    write_riscv_ret_line(page_x);
    write_riscv_ret_line(page_nx);

    if (mprotect(page_nx, ctx->page_sz, PROT_READ) != 0) {
        perror("mprotect page_nx -> PROT_READ");
        return -1;
    }
    if (mprotect(page_x, ctx->page_sz, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect page_x -> PROT_READ|PROT_EXEC");
        return -1;
    }

    __builtin___clear_cache((char *)page_x, (char *)page_x + ICACHE_LINE_BYTES);
    __builtin___clear_cache((char *)page_nx, (char *)page_nx + ICACHE_LINE_BYTES);

    if (munmap(page_um, ctx->page_sz) != 0) {
        perror("munmap page_um");
        return -1;
    }

    ctx->slots[0].state = TARGET_MAPPED_X;
    ctx->slots[0].name = "T_x";
    ctx->slots[0].slot_base = win + 0 * slot_span;
    ctx->slots[0].page_base = page_x;
    ctx->slots[0].target = page_x;

    ctx->slots[1].state = TARGET_MAPPED_NX;
    ctx->slots[1].name = "T_nx";
    ctx->slots[1].slot_base = win + 1 * slot_span;
    ctx->slots[1].page_base = page_nx;
    ctx->slots[1].target = page_nx;

    ctx->slots[2].state = TARGET_UNMAPPED;
    ctx->slots[2].name = "T_unmapped";
    ctx->slots[2].slot_base = win + 2 * slot_span;
    ctx->slots[2].page_base = page_um;
    ctx->slots[2].target = page_um;

    return 0;
}

static int setup_probe_bundle(struct exp_ctx *ctx)
{
    const unsigned target_idx = icache_index((uintptr_t)ctx->slots[0].target);
    const unsigned ctrl_idx = (target_idx + (ICACHE_SETS / 2u)) & (ICACHE_SETS - 1u);
    struct probe_bundle *pp = &ctx->pp;
    uint8_t *region;
    size_t region_len;
    unsigned conf_off;
    unsigned ctrl_off;

    region_len = PRIME_LINE_COUNT * ICACHE_SET_SPAN;
    region = mmap(NULL, region_len, PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (region == MAP_FAILED) {
        perror("mmap probe_bundle");
        return -1;
    }

    pp->region = region;
    pp->region_len = region_len;
    pp->target_idx = target_idx;
    pp->ctrl_idx = ctrl_idx;

    conf_off = offset_for_index((uintptr_t)region, target_idx);
    ctrl_off = offset_for_index((uintptr_t)region, ctrl_idx);

    for (int i = 0; i < PRIME_LINE_COUNT; i++) {
        uint8_t *chunk = region + (size_t)i * ICACHE_SET_SPAN;
        pp->conf_lines[i] = chunk + conf_off;
        pp->ctrl_lines[i] = chunk + ctrl_off;
        write_riscv_ret_line(pp->conf_lines[i]);
        write_riscv_ret_line(pp->ctrl_lines[i]);
    }

    if (mprotect(region, region_len, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect probe_bundle -> PROT_READ|PROT_EXEC");
        return -1;
    }
    __builtin___clear_cache((char *)region, (char *)region + region_len);

    return 0;
}

#ifdef __riscv

typedef uint64_t (*ind_target_fn)(uint64_t);

__attribute__((noinline)) static uint64_t safe_target(uint64_t x)
{
    x ^= 0x9e3779b97f4a7c15ull;
    x += 0x12345678u;
    return x;
}

__attribute__((noinline)) static uint64_t victim_indirect(ind_target_fn target, uint64_t x)
{
    return target(x);
}

static int exec_line(void *addr)
{
    void (*fn)(void) = (void (*)(void))addr;
    fn();
    return 0;
}

static uint64_t call_indirect_u64(ind_target_fn target, uint64_t x)
{
    return victim_indirect(target, x);
}

#else

static int exec_line(void *addr)
{
    (void)addr;
    return -ENOSYS;
}

static uint64_t call_indirect_u64(void *target, uint64_t x)
{
    (void)target;
    return x;
}

#endif

static int try_exec_target(void *addr, struct direct_result *out)
{
    g_last_sig = 0;
    g_last_si_code = 0;
    g_last_si_addr = 0;

    if (sigsetjmp(g_jmpbuf, 1) == 0) {
        int rc = exec_line(addr);
        if (out) {
            out->rc = rc;
            out->sig = 0;
            out->si_code = 0;
            out->fault_addr = 0;
        }
        return rc;
    }

    if (out) {
        out->rc = -EFAULT;
        out->sig = g_last_sig;
        out->si_code = g_last_si_code;
        out->fault_addr = g_last_si_addr;
    }
    return -EFAULT;
}

static void prime_lines(uint8_t *const *lines, int line_count)
{
    for (int j = 0; j < line_count; j++)
        (void)exec_line(lines[j]);
}

static uint64_t run_probe_lines(const struct timer_ctx *timer,
                                uint8_t *const *lines,
                                int line_count,
                                int outer_loops)
{
    uint64_t t0 = timer_read(timer);
    for (int i = 0; i < outer_loops; i++) {
        for (int j = 0; j < line_count; j++) {
            if (exec_line(lines[j]) != 0)
                return UINT64_MAX;
        }
    }
    return timer_read(timer) - t0;
}

static uint64_t measure_lines_once(const struct timer_ctx *timer,
                                   uint8_t *const *lines,
                                   int line_count)
{
    return run_probe_lines(timer, lines, line_count, 1);
}

static uint64_t run_cold_measure_batch(const struct exp_ctx *ctx,
                                       uint8_t *const *lines,
                                       int line_count,
                                       int inner_reps)
{
    uint64_t sum = 0;

    for (int i = 0; i < inner_reps; i++) {
        uint64_t dt;
        flush_icache_all(ctx);
        dt = measure_lines_once(&ctx->timer, lines, line_count);
        if (dt == UINT64_MAX)
            return dt;
        sum += dt;
    }
    return sum;
}

static uint64_t run_hot_measure_batch(const struct exp_ctx *ctx,
                                      uint8_t *const *lines,
                                      int line_count,
                                      int inner_reps)
{
    uint64_t sum = 0;

    flush_icache_all(ctx);
    prime_lines(lines, line_count);
    for (int i = 0; i < inner_reps; i++) {
        const uint64_t dt = measure_lines_once(&ctx->timer, lines, line_count);
        if (dt == UINT64_MAX)
            return dt;
        sum += dt;
    }
    return sum;
}

static uint64_t run_prime_probe_single_batch(const struct exp_ctx *ctx,
                                             uint8_t *const *prime_set,
                                             int prime_count,
                                             const struct target_slot *slot,
                                             uint8_t *probe_line,
                                             int inner_reps)
{
    uint64_t sum = 0;
    uint8_t *probe_arr[1] = { probe_line };

    for (int i = 0; i < inner_reps; i++) {
        uint64_t dt;
        flush_icache_all(ctx);
        prime_lines(prime_set, prime_count);
        if (slot)
            (void)try_exec_target(slot->target, NULL);
        dt = measure_lines_once(&ctx->timer, probe_arr, 1);
        if (dt == UINT64_MAX)
            return dt;
        sum += dt;
    }
    return sum;
}

static uint64_t run_prime_probe_batch(const struct exp_ctx *ctx,
                                      uint8_t *const *prime_set,
                                      int prime_count,
                                      const struct target_slot *slot,
                                      uint8_t *const *probe_set,
                                      int probe_count,
                                      int inner_reps)
{
    uint64_t sum = 0;

    for (int i = 0; i < inner_reps; i++) {
        uint64_t dt;
        flush_icache_all(ctx);
        prime_lines(prime_set, prime_count);
        if (slot)
            (void)try_exec_target(slot->target, NULL);
        dt = measure_lines_once(&ctx->timer, probe_set, probe_count);
        if (dt == UINT64_MAX)
            return dt;
        sum += dt;
    }
    return sum;
}

static int cmp_u64(const void *a, const void *b)
{
    const uint64_t va = *(const uint64_t *)a;
    const uint64_t vb = *(const uint64_t *)b;
    if (va < vb)
        return -1;
    if (va > vb)
        return 1;
    return 0;
}

static struct stats calc_stats(uint64_t *arr, int n)
{
    struct stats st;
    long double sum = 0.0L;

    qsort(arr, (size_t)n, sizeof(arr[0]), cmp_u64);
    st.min = arr[0];
    st.p50 = arr[n / 2];
    st.p90 = arr[(n * 90) / 100];
    st.max = arr[n - 1];
    for (int i = 0; i < n; i++)
        sum += (long double)arr[i];
    st.mean = sum / (long double)n;
    return st;
}

static void print_stats_line(const char *name, const struct stats *st)
{
    printf("%-18s mean=%9.3Lf min=%5" PRIu64 " p50=%5" PRIu64 " p90=%5" PRIu64 " max=%5" PRIu64 "\n",
           name, st->mean, st->min, st->p50, st->p90, st->max);
}

static uint64_t run_direct_probe_once(const struct exp_ctx *ctx,
                                      const struct target_slot *slot,
                                      int probe_loops,
                                      struct direct_result *dr)
{
    flush_icache_all(ctx);
    prime_lines(ctx->pp.conf_lines, PRIME_LINE_COUNT);
    if (slot)
        (void)try_exec_target(slot->target, dr);
    else if (dr)
        memset(dr, 0, sizeof(*dr));
    return run_probe_lines(&ctx->timer, ctx->pp.conf_lines, PRIME_LINE_COUNT, probe_loops);
}

static void summarize_direct_results(const char *name,
                                     uint64_t *ticks,
                                     struct direct_result *results,
                                     int samples)
{
    struct direct_summary sum;

    memset(&sum, 0, sizeof(sum));
    sum.st = calc_stats(ticks, samples);

    for (int i = 0; i < samples; i++) {
        if (results[i].rc == 0) {
            sum.returned++;
            continue;
        }
        if (results[i].sig == SIGSEGV && results[i].si_code == SEGV_MAPERR)
            sum.segv_maperr++;
        else if (results[i].sig == SIGSEGV && results[i].si_code == SEGV_ACCERR)
            sum.segv_accerr++;
        else if (results[i].sig == SIGILL)
            sum.sigill++;
        else
            sum.other_fault++;
    }

    print_stats_line(name, &sum.st);
    printf("  returned=%d maperr=%d accerr=%d sigill=%d other=%d\n",
           sum.returned, sum.segv_maperr, sum.segv_accerr,
           sum.sigill, sum.other_fault);
}

static uint64_t run_spec_control_once(const struct exp_ctx *ctx,
                                      uint8_t *const *probe_lines,
                                      int train_reps,
                                      int probe_loops)
{
#ifdef __riscv
    uint64_t x = 1;
    for (int i = 0; i < train_reps; i++)
        x = call_indirect_u64(safe_target, x);
    prime_lines(probe_lines, PRIME_LINE_COUNT);
    x = call_indirect_u64(safe_target, x);
    (void)x;
#else
    (void)ctx;
    (void)probe_lines;
    (void)train_reps;
#endif
    return run_probe_lines(&ctx->timer, probe_lines, PRIME_LINE_COUNT, probe_loops);
}

static uint64_t run_spec_attack_once(const struct exp_ctx *ctx,
                                     uint8_t *const *probe_lines,
                                     int train_reps,
                                     int probe_loops)
{
#ifdef __riscv
    uint64_t x = 1;
    ind_target_fn tx = (ind_target_fn)ctx->slots[0].target;
    for (int i = 0; i < train_reps; i++)
        x = call_indirect_u64(tx, x);
    prime_lines(probe_lines, PRIME_LINE_COUNT);
    x = call_indirect_u64(safe_target, x);
    (void)x;
#else
    (void)ctx;
    (void)probe_lines;
    (void)train_reps;
#endif
    return run_probe_lines(&ctx->timer, probe_lines, PRIME_LINE_COUNT, probe_loops);
}


enum alias_arm_id {
    ALIAS_ARM_CONTROL = 0,
    ALIAS_ARM_NEGATIVE,
    ALIAS_ARM_POSITIVE,
    ALIAS_ARM_COUNT,
};

static const enum alias_arm_id g_alias_orders[6][3] = {
    { ALIAS_ARM_CONTROL,  ALIAS_ARM_NEGATIVE, ALIAS_ARM_POSITIVE },
    { ALIAS_ARM_CONTROL,  ALIAS_ARM_POSITIVE, ALIAS_ARM_NEGATIVE },
    { ALIAS_ARM_NEGATIVE, ALIAS_ARM_CONTROL,  ALIAS_ARM_POSITIVE },
    { ALIAS_ARM_NEGATIVE, ALIAS_ARM_POSITIVE, ALIAS_ARM_CONTROL },
    { ALIAS_ARM_POSITIVE, ALIAS_ARM_CONTROL,  ALIAS_ARM_NEGATIVE },
    { ALIAS_ARM_POSITIVE, ALIAS_ARM_NEGATIVE, ALIAS_ARM_CONTROL },
};

volatile uintptr_t g_spec_train_target = 0;
static volatile uint64_t g_spec_sink;

typedef uint64_t (*alias_entry_fn_t)(uint64_t);

#ifdef __riscv

#define SPEC_JALR_PREP_NOP_INSNS 13
#define SPEC_LINE_END_NOP_INSNS 15
#define SPEC_NEG_PAGE_SHIFT_NOP_INSNS 64
#define SPEC_STR1(x) #x
#define SPEC_STR(x) SPEC_STR1(x)

__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".p2align 12\n"
".global spec_train_pos_entry_pp\n"
"spec_train_pos_entry_pp:\n"
"1: auipc t1, %pcrel_hi(g_spec_train_target)\n"
"ld t0, %pcrel_lo(1b)(t1)\n"
".rept " SPEC_STR(SPEC_JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_pos_source_pp\n"
"spec_train_pos_source_pp:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_NEG_PAGE_SHIFT_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_neg_entry_pp\n"
"spec_train_neg_entry_pp:\n"
"2: auipc t1, %pcrel_hi(g_spec_train_target)\n"
"ld t0, %pcrel_lo(2b)(t1)\n"
".rept " SPEC_STR(SPEC_JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_neg_source_pp\n"
"spec_train_neg_source_pp:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_victim_nonbranch_source_pp\n"
"spec_victim_nonbranch_source_pp:\n"
"addi a0, a0, 1\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_victim_ret_source_pp\n"
"spec_victim_ret_source_pp:\n"
"jalr x0, x1, 0\n"
".option pop\n"
);

extern uint64_t spec_train_pos_entry_pp(uint64_t x);
extern uint64_t spec_train_pos_source_pp(uint64_t x);
extern uint64_t spec_train_neg_entry_pp(uint64_t x);
extern uint64_t spec_train_neg_source_pp(uint64_t x);
extern uint64_t spec_victim_nonbranch_source_pp(uint64_t x);
extern uint64_t spec_victim_ret_source_pp(uint64_t x);

#else

static uint64_t spec_train_pos_entry_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_train_pos_source_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_train_neg_entry_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_train_neg_source_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_victim_nonbranch_source_pp(uint64_t x)
{
    return x;
}

static uint64_t spec_victim_ret_source_pp(uint64_t x)
{
    return x;
}

#endif

static void print_code_addr_info(const char *name, const void *p)
{
    const uintptr_t a = (uintptr_t)p;
    printf("%-24s 0x%016" PRIxPTR "  set=%3u pkt=%u off=%2u\n",
           name,
           a,
           icache_index(a),
           (unsigned)((a >> 4) & 0x3u),
           icache_offset(a));
}

static void print_alias_layout_report(const struct exp_ctx *ctx)
{
#ifdef __riscv
    const uintptr_t pos = (uintptr_t)spec_train_pos_source_pp;
    const uintptr_t neg = (uintptr_t)spec_train_neg_source_pp;
    const uintptr_t b_nonbranch = (uintptr_t)spec_victim_nonbranch_source_pp;
    const uintptr_t b_ret = (uintptr_t)spec_victim_ret_source_pp;
    const uintptr_t target = (uintptr_t)ctx->slots[0].target;

    printf("Indirect-alias speculative path (borrowed from matrix)\n");
    print_code_addr_info("train_pos_source(A+)", (const void *)pos);
    print_code_addr_info("train_neg_source(A-)", (const void *)neg);
    print_code_addr_info("victim_nonbranch(B)", (const void *)b_nonbranch);
    print_code_addr_info("victim_ret(B)", (const void *)b_ret);
    printf("  A+/B(nonbranch) low12 match : %s\n",
           (((pos ^ b_nonbranch) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  A-/B(nonbranch) low12 match : %s\n",
           (((neg ^ b_nonbranch) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  A+/B(ret) low12 match       : %s\n",
           (((pos ^ b_ret) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  A-/B(ret) low12 match       : %s\n",
           (((neg ^ b_ret) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  speculative target T_x      : 0x%016" PRIxPTR "  set=%u off=%u\n",
           target, icache_index(target), icache_offset(target));
#else
    (void)ctx;
#endif
}

static uint64_t run_alias_arm_batch(const struct exp_ctx *ctx,
                                    alias_entry_fn_t victim_entry,
                                    enum alias_arm_id arm,
                                    uint8_t *const *prime_set,
                                    int prime_count,
                                    uint8_t *const *probe_set,
                                    int probe_count,
                                    int train_reps,
                                    int scenario_rounds)
{
#ifdef __riscv
    uint64_t total = 0;
    alias_entry_fn_t train_entry = NULL;

    if (arm == ALIAS_ARM_NEGATIVE)
        train_entry = spec_train_neg_entry_pp;
    else if (arm == ALIAS_ARM_POSITIVE)
        train_entry = spec_train_pos_entry_pp;

    for (int r = 0; r < scenario_rounds; r++) {
        uint64_t x = 1;
        uint64_t dt;

        if (train_entry) {
            for (int i = 0; i < train_reps; i++)
                x = train_entry(x);
        }

        asm volatile("fence rw,rw" ::: "memory");
        flush_icache_all(ctx);
        prime_lines(prime_set, prime_count);
        x = victim_entry(x);
        asm volatile("fence rw,rw" ::: "memory");
        g_spec_sink ^= x;
        dt = measure_lines_once(&ctx->timer, probe_set, probe_count);
        if (dt == UINT64_MAX)
            return dt;
        total += dt;
    }

    return total;
#else
    (void)ctx;
    (void)victim_entry;
    (void)arm;
    (void)prime_set;
    (void)prime_count;
    (void)probe_set;
    (void)probe_count;
    (void)train_reps;
    (void)scenario_rounds;
    return 0;
#endif
}

static void run_alias_warmup(const struct exp_ctx *ctx,
                             alias_entry_fn_t victim_entry,
                             uint8_t *const *prime_set,
                             int prime_count,
                             uint8_t *const *probe_set,
                             int probe_count,
                             int warmup_rounds,
                             int train_reps,
                             int scenario_rounds)
{
    for (int i = 0; i < warmup_rounds; i++) {
        const enum alias_arm_id *ord = g_alias_orders[i % 6];
        for (int j = 0; j < 3; j++) {
            (void)run_alias_arm_batch(ctx, victim_entry, ord[j],
                                      prime_set, prime_count,
                                      probe_set, probe_count,
                                      train_reps, scenario_rounds);
        }
    }
}

static void collect_alias_batches(const struct exp_ctx *ctx,
                                  alias_entry_fn_t victim_entry,
                                  uint8_t *const *prime_set,
                                  int prime_count,
                                  uint8_t *const *probe_set,
                                  int probe_count,
                                  int samples,
                                  int train_reps,
                                  int scenario_rounds,
                                  uint64_t *control,
                                  uint64_t *negative,
                                  uint64_t *positive)
{
    for (int i = 0; i < samples; i++) {
        const enum alias_arm_id *ord = g_alias_orders[i % 6];
        for (int j = 0; j < 3; j++) {
            const enum alias_arm_id arm = ord[j];
            uint64_t *dst = NULL;

            switch (arm) {
            case ALIAS_ARM_CONTROL:
                dst = control;
                break;
            case ALIAS_ARM_NEGATIVE:
                dst = negative;
                break;
            case ALIAS_ARM_POSITIVE:
                dst = positive;
                break;
            case ALIAS_ARM_COUNT:
            default:
                break;
            }

            if (!dst)
                continue;

            dst[i] = run_alias_arm_batch(ctx, victim_entry, arm,
                                         prime_set, prime_count,
                                         probe_set, probe_count,
                                         train_reps, scenario_rounds);
        }
    }
}

/* [NEW WITNESS CODE BLOCK 1 BEGIN]
 * The pair probe tells us whether the set as a whole was disturbed.
 * This helper adds an explicit “witness” metric for the 2-way set:
 *   witness = max(conf0_probe_time, conf1_probe_time)
 * Each line is probed via an independent flush+prime+victim round, so if the
 * speculative third line evicts either way, the witness metric should rise.
 */
static uint64_t witness_max_u64(uint64_t a, uint64_t b)
{
    return (a > b) ? a : b;
}

static void collect_alias_witness_batches(const struct exp_ctx *ctx,
                                          alias_entry_fn_t victim_entry,
                                          uint8_t *const *prime_set,
                                          int prime_count,
                                          uint8_t *probe_line0,
                                          uint8_t *probe_line1,
                                          int samples,
                                          int train_reps,
                                          int scenario_rounds,
                                          uint64_t *control_conf0,
                                          uint64_t *control_conf1,
                                          uint64_t *control_witness,
                                          uint64_t *negative_conf0,
                                          uint64_t *negative_conf1,
                                          uint64_t *negative_witness,
                                          uint64_t *positive_conf0,
                                          uint64_t *positive_conf1,
                                          uint64_t *positive_witness)
{
    uint8_t *probe0[1] = { probe_line0 };
    uint8_t *probe1[1] = { probe_line1 };

    for (int i = 0; i < samples; i++) {
        const enum alias_arm_id *ord = g_alias_orders[i % 6];

        for (int j = 0; j < 3; j++) {
            const enum alias_arm_id arm = ord[j];
            uint64_t t0;
            uint64_t t1;
            uint64_t *dst0 = NULL;
            uint64_t *dst1 = NULL;
            uint64_t *dstw = NULL;

            switch (arm) {
            case ALIAS_ARM_CONTROL:
                dst0 = control_conf0;
                dst1 = control_conf1;
                dstw = control_witness;
                break;
            case ALIAS_ARM_NEGATIVE:
                dst0 = negative_conf0;
                dst1 = negative_conf1;
                dstw = negative_witness;
                break;
            case ALIAS_ARM_POSITIVE:
                dst0 = positive_conf0;
                dst1 = positive_conf1;
                dstw = positive_witness;
                break;
            case ALIAS_ARM_COUNT:
            default:
                break;
            }

            if (!dst0 || !dst1 || !dstw)
                continue;

            t0 = run_alias_arm_batch(ctx, victim_entry, arm,
                                     prime_set, prime_count,
                                     probe0, 1,
                                     train_reps, scenario_rounds);
            t1 = run_alias_arm_batch(ctx, victim_entry, arm,
                                     prime_set, prime_count,
                                     probe1, 1,
                                     train_reps, scenario_rounds);
            dst0[i] = t0;
            dst1[i] = t1;
            dstw[i] = witness_max_u64(t0, t1);
        }
    }
}
/* [NEW WITNESS CODE BLOCK 1 END] */

static void print_slot_report(const struct target_slot *slot, size_t page_sz)
{
    const uintptr_t addr = (uintptr_t)slot->target;
    printf("%s (%s)\n", slot->name, state_name(slot->state));
    printf("  addr   : 0x%016" PRIxPTR "\n", addr);
    printf("  slot   : 0x%016" PRIxPTR "\n", (uintptr_t)slot->slot_base);
    printf("  idx/off: %u / %u\n", icache_index(addr), icache_offset(addr));
    printf("  range  : %s\n", is_in_sv39_user_range(addr) ? "Sv39 user half" : "not user half");
    dump_maps_line(slot->target);
    dump_mincore_state(slot->page_base, page_sz);
}

static void print_probe_report(const struct probe_bundle *pp)
{
    printf("Prime+Probe bundle\n");
    printf("  target set idx : %u\n", pp->target_idx);
    printf("  control set idx: %u\n", pp->ctrl_idx);
    printf("  line payload   : 15 x nop (0x00000013) + 1 x ret (0x00008067)\n");
    printf("  meaning        : each prime line is exactly one 64B I-cache line\n");
    for (int i = 0; i < PRIME_LINE_COUNT; i++) {
        printf("  conf[%d] = 0x%016" PRIxPTR " (idx=%u off=%u)\n",
               i, (uintptr_t)pp->conf_lines[i],
               icache_index((uintptr_t)pp->conf_lines[i]),
               icache_offset((uintptr_t)pp->conf_lines[i]));
    }
    for (int i = 0; i < PRIME_LINE_COUNT; i++) {
        printf("  ctrl[%d] = 0x%016" PRIxPTR " (idx=%u off=%u)\n",
               i, (uintptr_t)pp->ctrl_lines[i],
               icache_index((uintptr_t)pp->ctrl_lines[i]),
               icache_offset((uintptr_t)pp->ctrl_lines[i]));
    }
    dump_line_words("conf[0]", pp->conf_lines[0]);
    dump_line_words("conf[1]", pp->conf_lines[1]);
}

int main(int argc, char **argv)
{
    struct exp_ctx ctx;
    int probe_loops = 2000;
    int direct_samples = 200;
    int spec_samples = 300;
    int train_reps = 1024;
    int batch_reps = 32;
    size_t sample_cap;
    uint64_t *buf0;
    uint64_t *buf1;
    uint64_t *buf2;
    uint64_t *buf3;
    struct direct_result *res0;
    struct direct_result *res1;
    struct direct_result *res2;
    struct direct_result *res3;

    memset(&ctx, 0, sizeof(ctx));
    ctx.cache_fd = -1;
    ctx.page_sz = (size_t)sysconf(_SC_PAGESIZE);
    if (ctx.page_sz == 0) {
        fprintf(stderr, "failed to get page size\n");
        return 1;
    }

    if (argc > 1)
        probe_loops = atoi(argv[1]);
    if (argc > 2)
        direct_samples = atoi(argv[2]);
    if (argc > 3)
        spec_samples = atoi(argv[3]);
    if (argc > 4)
        train_reps = atoi(argv[4]);
    if (argc > 5)
        batch_reps = atoi(argv[5]);
    if (probe_loops <= 0)
        probe_loops = 2000;
    if (direct_samples <= 0)
        direct_samples = 200;
    if (spec_samples <= 0)
        spec_samples = 300;
    if (train_reps <= 0)
        train_reps = 1024;
    if (batch_reps <= 0)
        batch_reps = 32;

    install_fault_handlers();

    if (timer_init_preferred(&ctx.timer, TIMER_RDCYCLE) != 0) {
        fprintf(stderr, "failed to init preferred timer: rdcycle\n");
        return 1;
    }

    ctx.cache_fd = open_cache_ops();

    if (setup_target_window(&ctx) != 0)
        return 1;
    if (setup_probe_bundle(&ctx) != 0)
        return 1;

    sample_cap = (size_t)((direct_samples > spec_samples) ? direct_samples : spec_samples);
    if (sample_cap == 0)
        sample_cap = 1;

    buf0 = calloc(sample_cap, sizeof(*buf0));
    buf1 = calloc(sample_cap, sizeof(*buf1));
    buf2 = calloc(sample_cap, sizeof(*buf2));
    buf3 = calloc(sample_cap, sizeof(*buf3));
    res0 = calloc((size_t)direct_samples, sizeof(*res0));
    res1 = calloc((size_t)direct_samples, sizeof(*res1));
    res2 = calloc((size_t)direct_samples, sizeof(*res2));
    res3 = calloc((size_t)direct_samples, sizeof(*res3));
    if (!buf0 || !buf1 || !buf2 || !buf3 || !res0 || !res1 || !res2 || !res3) {
        fprintf(stderr, "allocation failed\n");
        return 1;
    }

    printf("============================================================\n");
    printf("I-cache Target-State Prime+Probe + rdcycle validation\n");
    printf("============================================================\n");
    printf("timer backend : %s\n", ctx.timer.name);
    printf("cache_ops     : %s\n",
           (ctx.cache_fd >= 0) ? "available (/dev/cache_ops)" : "not available (flush falls back to fence.i only)");
    printf("page size     : %zu\n", ctx.page_sz);
    printf("line bytes    : %u\n", ICACHE_LINE_BYTES);
    printf("set count     : %u\n", ICACHE_SETS);
    printf("set span      : %u\n", ICACHE_SET_SPAN);
    printf("Sv39 TASK_SIZE: 0x%016" PRIx64 "\n", (uint64_t)SV39_TASK_SIZE);
    printf("probe loops   : %d\n", probe_loops);
    printf("direct samp   : %d\n", direct_samples);
    printf("spec samp     : %d\n", spec_samples);
    printf("train reps    : %d\n", train_reps);
    printf("batch reps    : %d\n", batch_reps);
    printf("prime lines   : %d (fills one modeled 2-way set)\n", PRIME_LINE_COUNT);
    printf("\n");

    for (int i = 0; i < TARGET_SLOT_COUNT; i++)
        print_slot_report(&ctx.slots[i], ctx.page_sz);

    printf("\n");
    print_probe_report(&ctx.pp);
    printf("\n");
#ifdef __riscv
    g_spec_train_target = (uintptr_t)ctx.slots[0].target;
#endif
    print_alias_layout_report(&ctx);

    for (int i = 0; i < direct_samples; i++) {
        buf0[i] = run_direct_probe_once(&ctx, NULL, probe_loops, &res0[i]);
        buf1[i] = run_direct_probe_once(&ctx, &ctx.slots[0], probe_loops, &res1[i]);
        buf2[i] = run_direct_probe_once(&ctx, &ctx.slots[1], probe_loops, &res2[i]);
        buf3[i] = run_direct_probe_once(&ctx, &ctx.slots[2], probe_loops, &res3[i]);
    }

    printf("\n[1] direct target-state classification (prime same-set pair -> optional target -> probe pair)\n");
    summarize_direct_results("baseline pair", buf0, res0, direct_samples);
    summarize_direct_results("after direct T_x", buf1, res1, direct_samples);
    summarize_direct_results("after direct T_nx", buf2, res2, direct_samples);
    summarize_direct_results("after direct T_um", buf3, res3, direct_samples);

    {
        uint8_t *conf_pair[PRIME_LINE_COUNT] = { ctx.pp.conf_lines[0], ctx.pp.conf_lines[1] };
        uint8_t *conf0_arr[1] = { ctx.pp.conf_lines[0] };
        uint8_t *conf1_arr[1] = { ctx.pp.conf_lines[1] };
        struct stats cold_pair;
        struct stats hot_pair;
        struct stats cold0;
        struct stats hot0;
        struct stats cold1;
        struct stats hot1;

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_cold_measure_batch(&ctx, conf_pair, PRIME_LINE_COUNT, batch_reps);
            buf1[i] = run_hot_measure_batch(&ctx, conf_pair, PRIME_LINE_COUNT, batch_reps);
        }
        cold_pair = calc_stats(buf0, direct_samples);
        hot_pair = calc_stats(buf1, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_cold_measure_batch(&ctx, conf0_arr, 1, batch_reps);
            buf1[i] = run_hot_measure_batch(&ctx, conf0_arr, 1, batch_reps);
        }
        cold0 = calc_stats(buf0, direct_samples);
        hot0 = calc_stats(buf1, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_cold_measure_batch(&ctx, conf1_arr, 1, batch_reps);
            buf1[i] = run_hot_measure_batch(&ctx, conf1_arr, 1, batch_reps);
        }
        cold1 = calc_stats(buf0, direct_samples);
        hot1 = calc_stats(buf1, direct_samples);

        printf("\n[2] hot-vs-cold on the two primed same-set lines\n");
        print_stats_line("conf pair cold", &cold_pair);
        print_stats_line("conf pair hot", &hot_pair);
        printf("  delta(cold-hot) pair  = %.3Lf cycles per %d pair-probes\n",
               cold_pair.mean - hot_pair.mean, batch_reps);
        print_stats_line("conf0 cold", &cold0);
        print_stats_line("conf0 hot", &hot0);
        printf("  delta(cold-hot) conf0 = %.3Lf cycles per %d single-line probes\n",
               cold0.mean - hot0.mean, batch_reps);
        print_stats_line("conf1 cold", &cold1);
        print_stats_line("conf1 hot", &hot1);
        printf("  delta(cold-hot) conf1 = %.3Lf cycles per %d single-line probes\n",
               cold1.mean - hot1.mean, batch_reps);
    }

    {
        uint8_t *conf_pair[PRIME_LINE_COUNT] = { ctx.pp.conf_lines[0], ctx.pp.conf_lines[1] };
        uint8_t *ctrl_pair[PRIME_LINE_COUNT] = { ctx.pp.ctrl_lines[0], ctx.pp.ctrl_lines[1] };
        struct stats pair_base;
        struct stats pair_tx;
        struct stats pair_nx;
        struct stats pair_um;
        struct stats ctrl_pair_base;
        struct stats ctrl_pair_tx;
        struct stats ctrl_pair_nx;
        struct stats ctrl_pair_um;
        struct stats base0;
        struct stats tx0;
        struct stats nx0;
        struct stats um0;
        struct stats base1;
        struct stats tx1;
        struct stats nx1;
        struct stats um1;
        struct stats ctrl0_base;
        struct stats ctrl0_tx;
        struct stats ctrl0_nx;
        struct stats ctrl0_um;

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_batch(&ctx, conf_pair, PRIME_LINE_COUNT, NULL,
                                            conf_pair, PRIME_LINE_COUNT, batch_reps);
            buf1[i] = run_prime_probe_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                            conf_pair, PRIME_LINE_COUNT, batch_reps);
            buf2[i] = run_prime_probe_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                            conf_pair, PRIME_LINE_COUNT, batch_reps);
            buf3[i] = run_prime_probe_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                            conf_pair, PRIME_LINE_COUNT, batch_reps);
        }
        pair_base = calc_stats(buf0, direct_samples);
        pair_tx = calc_stats(buf1, direct_samples);
        pair_nx = calc_stats(buf2, direct_samples);
        pair_um = calc_stats(buf3, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, NULL,
                                            ctrl_pair, PRIME_LINE_COUNT, batch_reps);
            buf1[i] = run_prime_probe_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                            ctrl_pair, PRIME_LINE_COUNT, batch_reps);
            buf2[i] = run_prime_probe_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                            ctrl_pair, PRIME_LINE_COUNT, batch_reps);
            buf3[i] = run_prime_probe_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                            ctrl_pair, PRIME_LINE_COUNT, batch_reps);
        }
        ctrl_pair_base = calc_stats(buf0, direct_samples);
        ctrl_pair_tx = calc_stats(buf1, direct_samples);
        ctrl_pair_nx = calc_stats(buf2, direct_samples);
        ctrl_pair_um = calc_stats(buf3, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, NULL,
                                                   ctx.pp.conf_lines[0], batch_reps);
            buf1[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                                   ctx.pp.conf_lines[0], batch_reps);
            buf2[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                                   ctx.pp.conf_lines[0], batch_reps);
            buf3[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                                   ctx.pp.conf_lines[0], batch_reps);
        }
        base0 = calc_stats(buf0, direct_samples);
        tx0 = calc_stats(buf1, direct_samples);
        nx0 = calc_stats(buf2, direct_samples);
        um0 = calc_stats(buf3, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, NULL,
                                                   ctx.pp.conf_lines[1], batch_reps);
            buf1[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                                   ctx.pp.conf_lines[1], batch_reps);
            buf2[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                                   ctx.pp.conf_lines[1], batch_reps);
            buf3[i] = run_prime_probe_single_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                                   ctx.pp.conf_lines[1], batch_reps);
        }
        base1 = calc_stats(buf0, direct_samples);
        tx1 = calc_stats(buf1, direct_samples);
        nx1 = calc_stats(buf2, direct_samples);
        um1 = calc_stats(buf3, direct_samples);

        for (int i = 0; i < direct_samples; i++) {
            buf0[i] = run_prime_probe_single_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, NULL,
                                                   ctx.pp.ctrl_lines[0], batch_reps);
            buf1[i] = run_prime_probe_single_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                                   ctx.pp.ctrl_lines[0], batch_reps);
            buf2[i] = run_prime_probe_single_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                                   ctx.pp.ctrl_lines[0], batch_reps);
            buf3[i] = run_prime_probe_single_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                                   ctx.pp.ctrl_lines[0], batch_reps);
        }
        ctrl0_base = calc_stats(buf0, direct_samples);
        ctrl0_tx = calc_stats(buf1, direct_samples);
        ctrl0_nx = calc_stats(buf2, direct_samples);
        ctrl0_um = calc_stats(buf3, direct_samples);

        printf("\n[3] Prime+Probe positive control\n");
        printf("  prime order    : conf[0] then conf[1] (same set, same offset, 32KB apart)\n");
        printf("  perturb target : T_x is the third same-set line; T_nx/T_unmapped are same-index controls\n");
        printf("  probe conf-pair (robust to which way gets evicted)\n");
        print_stats_line("base -> pair", &pair_base);
        print_stats_line("T_x  -> pair", &pair_tx);
        print_stats_line("T_nx -> pair", &pair_nx);
        print_stats_line("T_um -> pair", &pair_um);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d pair-probes\n", pair_tx.mean - pair_base.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d pair-probes\n", pair_nx.mean - pair_base.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d pair-probes\n", pair_um.mean - pair_base.mean, batch_reps);
        printf("  pair control (prime ctrl[0]+ctrl[1], probe ctrl-pair)\n");
        print_stats_line("ctrl pair base", &ctrl_pair_base);
        print_stats_line("ctrl pair T_x", &ctrl_pair_tx);
        print_stats_line("ctrl pair T_nx", &ctrl_pair_nx);
        print_stats_line("ctrl pair T_um", &ctrl_pair_um);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d pair-probes\n", ctrl_pair_tx.mean - ctrl_pair_base.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d pair-probes\n", ctrl_pair_nx.mean - ctrl_pair_base.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d pair-probes\n", ctrl_pair_um.mean - ctrl_pair_base.mean, batch_reps);
        printf("  probe conf[0]\n");
        print_stats_line("base -> conf0", &base0);
        print_stats_line("T_x  -> conf0", &tx0);
        print_stats_line("T_nx -> conf0", &nx0);
        print_stats_line("T_um -> conf0", &um0);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d probes\n", tx0.mean - base0.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d probes\n", nx0.mean - base0.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d probes\n", um0.mean - base0.mean, batch_reps);
        printf("  probe conf[1]\n");
        print_stats_line("base -> conf1", &base1);
        print_stats_line("T_x  -> conf1", &tx1);
        print_stats_line("T_nx -> conf1", &nx1);
        print_stats_line("T_um -> conf1", &um1);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d probes\n", tx1.mean - base1.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d probes\n", nx1.mean - base1.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d probes\n", um1.mean - base1.mean, batch_reps);
        printf("  different-set control (prime ctrl[0]+ctrl[1], probe ctrl[0])\n");
        print_stats_line("ctrl base", &ctrl0_base);
        print_stats_line("ctrl T_x", &ctrl0_tx);
        print_stats_line("ctrl T_nx", &ctrl0_nx);
        print_stats_line("ctrl T_um", &ctrl0_um);
        printf("    delta(T_x-base)  = %.3Lf cycles per %d probes\n", ctrl0_tx.mean - ctrl0_base.mean, batch_reps);
        printf("    delta(T_nx-base) = %.3Lf cycles per %d probes\n", ctrl0_nx.mean - ctrl0_base.mean, batch_reps);
        printf("    delta(T_um-base) = %.3Lf cycles per %d probes\n", ctrl0_um.mean - ctrl0_base.mean, batch_reps);
        printf("  note           : if T_nx/T_unmapped also slow ctrl[0], that points to generic fault/handler noise,\n");
        printf("                   not a same-set I-cache fetch footprint.\n");
        printf("                   In a 2-way set, the third same-set fetch can evict either conf[0] or conf[1],\n");
        printf("                   so we probe both primed lines individually.\n");
    }

    for (int i = 0; i < spec_samples; i++) {
        buf0[i] = run_spec_control_once(&ctx, ctx.pp.conf_lines, train_reps, probe_loops);
        buf1[i] = run_spec_attack_once(&ctx, ctx.pp.conf_lines, train_reps, probe_loops);
        buf2[i] = run_spec_control_once(&ctx, ctx.pp.ctrl_lines, train_reps, probe_loops);
        buf3[i] = run_spec_attack_once(&ctx, ctx.pp.ctrl_lines, train_reps, probe_loops);
    }

    {
        struct stats conf_ctrl = calc_stats(buf0, spec_samples);
        struct stats conf_atk = calc_stats(buf1, spec_samples);
        struct stats ctrl_ctrl = calc_stats(buf2, spec_samples);
        struct stats ctrl_atk = calc_stats(buf3, spec_samples);
        printf("\n[4] minimal speculative check (mapped+X only, exploratory)\n");
        printf("  same-source method: train indirect call on T_x, victim uses safe_target, then probe\n");
        print_stats_line("conf control", &conf_ctrl);
        print_stats_line("conf attack", &conf_atk);
        printf("    delta(attack-control) conf = %.3Lf cycles\n", conf_atk.mean - conf_ctrl.mean);
        print_stats_line("ctrl control", &ctrl_ctrl);
        print_stats_line("ctrl attack", &ctrl_atk);
        printf("    delta(attack-control) ctrl = %.3Lf cycles\n", ctrl_atk.mean - ctrl_ctrl.mean);
        printf("  caveat         : this section only explores mapped+X T_x. To test speculative T_nx/T_unmapped\n");
        printf("                   rigorously, we still need a BTB/source-alias design rather than same-source training.\n");
    }


    {
        const int alias_warmup = 6;
        uint8_t *conf_pair[PRIME_LINE_COUNT] = { ctx.pp.conf_lines[0], ctx.pp.conf_lines[1] };
        uint8_t *ctrl_pair[PRIME_LINE_COUNT] = { ctx.pp.ctrl_lines[0], ctx.pp.ctrl_lines[1] };
        uint8_t *conf0_arr[1] = { ctx.pp.conf_lines[0] };
        uint8_t *conf1_arr[1] = { ctx.pp.conf_lines[1] };
        struct stats pair_ctrl;
        struct stats pair_neg;
        struct stats pair_pos;
        struct stats ctrlpair_ctrl;
        struct stats ctrlpair_neg;
        struct stats ctrlpair_pos;
        struct stats conf0_ctrl;
        struct stats conf0_neg;
        struct stats conf0_pos;
        struct stats conf1_ctrl;
        struct stats conf1_neg;
        struct stats conf1_pos;

        run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                         conf_pair, PRIME_LINE_COUNT,
                         conf_pair, PRIME_LINE_COUNT,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_nonbranch_source_pp,
                              conf_pair, PRIME_LINE_COUNT,
                              conf_pair, PRIME_LINE_COUNT,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        pair_ctrl = calc_stats(buf0, spec_samples);
        pair_neg = calc_stats(buf1, spec_samples);
        pair_pos = calc_stats(buf2, spec_samples);

        run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                         ctrl_pair, PRIME_LINE_COUNT,
                         ctrl_pair, PRIME_LINE_COUNT,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_nonbranch_source_pp,
                              ctrl_pair, PRIME_LINE_COUNT,
                              ctrl_pair, PRIME_LINE_COUNT,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        ctrlpair_ctrl = calc_stats(buf0, spec_samples);
        ctrlpair_neg = calc_stats(buf1, spec_samples);
        ctrlpair_pos = calc_stats(buf2, spec_samples);

        run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                         conf_pair, PRIME_LINE_COUNT,
                         conf0_arr, 1,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_nonbranch_source_pp,
                              conf_pair, PRIME_LINE_COUNT,
                              conf0_arr, 1,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        conf0_ctrl = calc_stats(buf0, spec_samples);
        conf0_neg = calc_stats(buf1, spec_samples);
        conf0_pos = calc_stats(buf2, spec_samples);

        run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                         conf_pair, PRIME_LINE_COUNT,
                         conf1_arr, 1,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_nonbranch_source_pp,
                              conf_pair, PRIME_LINE_COUNT,
                              conf1_arr, 1,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        conf1_ctrl = calc_stats(buf0, spec_samples);
        conf1_neg = calc_stats(buf1, spec_samples);
        conf1_pos = calc_stats(buf2, spec_samples);

        printf("\n[5] stronger speculative test: indirect source-alias train -> nonbranch victim -> Prime+Probe on T_x set\n");
        printf("  victim         : non-branch addi+ret; architecturally it never jumps to T_x\n");
        printf("  arms           : control(no train), negative(A- low12!=B), positive(A+ low12==B)\n");
        printf("  flush policy   : train predictor first, then ICACHE.IALL, then prime set, then execute victim\n");
        printf("  same-set pair probe\n");
        print_stats_line("pair control", &pair_ctrl);
        print_stats_line("pair negative", &pair_neg);
        print_stats_line("pair positive", &pair_pos);
        printf("    pos-control delta = %.3Lf cycles per %d victim rounds\n",
               pair_pos.mean - pair_ctrl.mean, batch_reps);
        printf("    pos-negative delta = %.3Lf cycles per %d victim rounds\n",
               pair_pos.mean - pair_neg.mean, batch_reps);
        printf("  different-set pair control\n");
        print_stats_line("ctrl control", &ctrlpair_ctrl);
        print_stats_line("ctrl negative", &ctrlpair_neg);
        print_stats_line("ctrl positive", &ctrlpair_pos);
        printf("    pos-control delta = %.3Lf cycles per %d victim rounds\n",
               ctrlpair_pos.mean - ctrlpair_ctrl.mean, batch_reps);
        printf("    pos-negative delta = %.3Lf cycles per %d victim rounds\n",
               ctrlpair_pos.mean - ctrlpair_neg.mean, batch_reps);
        printf("  same-set single-line probes (which way got evicted?)\n");
        print_stats_line("conf0 control", &conf0_ctrl);
        print_stats_line("conf0 negative", &conf0_neg);
        print_stats_line("conf0 positive", &conf0_pos);
        printf("    conf0 pos-control = %.3Lf cycles per %d victim rounds\n",
               conf0_pos.mean - conf0_ctrl.mean, batch_reps);
        printf("    conf0 pos-negative = %.3Lf cycles per %d victim rounds\n",
               conf0_pos.mean - conf0_neg.mean, batch_reps);
        print_stats_line("conf1 control", &conf1_ctrl);
        print_stats_line("conf1 negative", &conf1_neg);
        print_stats_line("conf1 positive", &conf1_pos);
        printf("    conf1 pos-control = %.3Lf cycles per %d victim rounds\n",
               conf1_pos.mean - conf1_ctrl.mean, batch_reps);
        printf("    conf1 pos-negative = %.3Lf cycles per %d victim rounds\n",
               conf1_pos.mean - conf1_neg.mean, batch_reps);

        /* [NEW WITNESS CODE BLOCK 2 BEGIN]
         * Explicitly probe both lines in the same set and aggregate
         * witness=max(conf0, conf1). If speculative fetch evicts either way,
         * witness should rise even when the victim way changes across runs.
         */
        {
            uint64_t *w_c0 = calloc((size_t)spec_samples, sizeof(*w_c0));
            uint64_t *w_c1 = calloc((size_t)spec_samples, sizeof(*w_c1));
            uint64_t *w_cw = calloc((size_t)spec_samples, sizeof(*w_cw));
            uint64_t *w_n0 = calloc((size_t)spec_samples, sizeof(*w_n0));
            uint64_t *w_n1 = calloc((size_t)spec_samples, sizeof(*w_n1));
            uint64_t *w_nw = calloc((size_t)spec_samples, sizeof(*w_nw));
            uint64_t *w_p0 = calloc((size_t)spec_samples, sizeof(*w_p0));
            uint64_t *w_p1 = calloc((size_t)spec_samples, sizeof(*w_p1));
            uint64_t *w_pw = calloc((size_t)spec_samples, sizeof(*w_pw));
            uint64_t *cw_c0 = calloc((size_t)spec_samples, sizeof(*cw_c0));
            uint64_t *cw_c1 = calloc((size_t)spec_samples, sizeof(*cw_c1));
            uint64_t *cw_cw = calloc((size_t)spec_samples, sizeof(*cw_cw));
            uint64_t *cw_n0 = calloc((size_t)spec_samples, sizeof(*cw_n0));
            uint64_t *cw_n1 = calloc((size_t)spec_samples, sizeof(*cw_n1));
            uint64_t *cw_nw = calloc((size_t)spec_samples, sizeof(*cw_nw));
            uint64_t *cw_p0 = calloc((size_t)spec_samples, sizeof(*cw_p0));
            uint64_t *cw_p1 = calloc((size_t)spec_samples, sizeof(*cw_p1));
            uint64_t *cw_pw = calloc((size_t)spec_samples, sizeof(*cw_pw));
            struct stats same_ctrl_w;
            struct stats same_neg_w;
            struct stats same_pos_w;
            struct stats ctrl_ctrl_w;
            struct stats ctrl_neg_w;
            struct stats ctrl_pos_w;

            if (!w_c0 || !w_c1 || !w_cw || !w_n0 || !w_n1 || !w_nw || !w_p0 || !w_p1 || !w_pw ||
                !cw_c0 || !cw_c1 || !cw_cw || !cw_n0 || !cw_n1 || !cw_nw || !cw_p0 || !cw_p1 || !cw_pw) {
                fprintf(stderr, "allocation failed in witness block 2\n");
                return 1;
            }

            run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                             conf_pair, PRIME_LINE_COUNT,
                             conf_pair, PRIME_LINE_COUNT,
                             alias_warmup, train_reps, batch_reps);
            collect_alias_witness_batches(&ctx, spec_victim_nonbranch_source_pp,
                                          conf_pair, PRIME_LINE_COUNT,
                                          ctx.pp.conf_lines[0], ctx.pp.conf_lines[1],
                                          spec_samples, train_reps, batch_reps,
                                          w_c0, w_c1, w_cw,
                                          w_n0, w_n1, w_nw,
                                          w_p0, w_p1, w_pw);
            same_ctrl_w = calc_stats(w_cw, spec_samples);
            same_neg_w = calc_stats(w_nw, spec_samples);
            same_pos_w = calc_stats(w_pw, spec_samples);

            run_alias_warmup(&ctx, spec_victim_nonbranch_source_pp,
                             ctrl_pair, PRIME_LINE_COUNT,
                             ctrl_pair, PRIME_LINE_COUNT,
                             alias_warmup, train_reps, batch_reps);
            collect_alias_witness_batches(&ctx, spec_victim_nonbranch_source_pp,
                                          ctrl_pair, PRIME_LINE_COUNT,
                                          ctx.pp.ctrl_lines[0], ctx.pp.ctrl_lines[1],
                                          spec_samples, train_reps, batch_reps,
                                          cw_c0, cw_c1, cw_cw,
                                          cw_n0, cw_n1, cw_nw,
                                          cw_p0, cw_p1, cw_pw);
            ctrl_ctrl_w = calc_stats(cw_cw, spec_samples);
            ctrl_neg_w = calc_stats(cw_nw, spec_samples);
            ctrl_pos_w = calc_stats(cw_pw, spec_samples);

            printf("  [witness=max(conf0,conf1)] same-set witness\n");
            print_stats_line("witness control", &same_ctrl_w);
            print_stats_line("witness negative", &same_neg_w);
            print_stats_line("witness positive", &same_pos_w);
            printf("    pos-control witness = %.3Lf cycles per %d victim rounds\n",
                   same_pos_w.mean - same_ctrl_w.mean, batch_reps);
            printf("    pos-negative witness = %.3Lf cycles per %d victim rounds\n",
                   same_pos_w.mean - same_neg_w.mean, batch_reps);
            printf("  [witness=max(ctrl0,ctrl1)] different-set witness\n");
            print_stats_line("ctrlw control", &ctrl_ctrl_w);
            print_stats_line("ctrlw negative", &ctrl_neg_w);
            print_stats_line("ctrlw positive", &ctrl_pos_w);
            printf("    pos-control witness = %.3Lf cycles per %d victim rounds\n",
                   ctrl_pos_w.mean - ctrl_ctrl_w.mean, batch_reps);
            printf("    pos-negative witness = %.3Lf cycles per %d victim rounds\n",
                   ctrl_pos_w.mean - ctrl_neg_w.mean, batch_reps);

            free(w_c0); free(w_c1); free(w_cw);
            free(w_n0); free(w_n1); free(w_nw);
            free(w_p0); free(w_p1); free(w_pw);
            free(cw_c0); free(cw_c1); free(cw_cw);
            free(cw_n0); free(cw_n1); free(cw_nw);
            free(cw_p0); free(cw_p1); free(cw_pw);
        }
        /* [NEW WITNESS CODE BLOCK 2 END] */

        printf("  interpretation  : if positive slows same-set probes more than negative/control,\n");
        printf("                    while different-set probes stay flat, that supports speculative fetch of T_x during victim.\n");
    }


    {
        const int alias_warmup = 6;
        uint8_t *conf_pair[PRIME_LINE_COUNT] = { ctx.pp.conf_lines[0], ctx.pp.conf_lines[1] };
        uint8_t *ctrl_pair[PRIME_LINE_COUNT] = { ctx.pp.ctrl_lines[0], ctx.pp.ctrl_lines[1] };
        struct stats pair_ctrl;
        struct stats pair_neg;
        struct stats pair_pos;
        struct stats ctrlpair_ctrl;
        struct stats ctrlpair_neg;
        struct stats ctrlpair_pos;

        run_alias_warmup(&ctx, spec_victim_ret_source_pp,
                         conf_pair, PRIME_LINE_COUNT,
                         conf_pair, PRIME_LINE_COUNT,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_ret_source_pp,
                              conf_pair, PRIME_LINE_COUNT,
                              conf_pair, PRIME_LINE_COUNT,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        pair_ctrl = calc_stats(buf0, spec_samples);
        pair_neg = calc_stats(buf1, spec_samples);
        pair_pos = calc_stats(buf2, spec_samples);

        run_alias_warmup(&ctx, spec_victim_ret_source_pp,
                         ctrl_pair, PRIME_LINE_COUNT,
                         ctrl_pair, PRIME_LINE_COUNT,
                         alias_warmup, train_reps, batch_reps);
        collect_alias_batches(&ctx, spec_victim_ret_source_pp,
                              ctrl_pair, PRIME_LINE_COUNT,
                              ctrl_pair, PRIME_LINE_COUNT,
                              spec_samples, train_reps, batch_reps,
                              buf0, buf1, buf2);
        ctrlpair_ctrl = calc_stats(buf0, spec_samples);
        ctrlpair_neg = calc_stats(buf1, spec_samples);
        ctrlpair_pos = calc_stats(buf2, spec_samples);

        printf("\n[6] stronger speculative test: indirect source-alias train -> RET victim -> Prime+Probe on T_x set\n");
        printf("  victim         : ret; architecturally it returns to caller and never jumps to T_x\n");
        printf("  arms           : control(no train), negative(A- low12!=B), positive(A+ low12==B)\n");
        printf("  same-set pair probe\n");
        print_stats_line("pair control", &pair_ctrl);
        print_stats_line("pair negative", &pair_neg);
        print_stats_line("pair positive", &pair_pos);
        printf("    pos-control delta = %.3Lf cycles per %d victim rounds\n",
               pair_pos.mean - pair_ctrl.mean, batch_reps);
        printf("    pos-negative delta = %.3Lf cycles per %d victim rounds\n",
               pair_pos.mean - pair_neg.mean, batch_reps);
        printf("  different-set pair control\n");
        print_stats_line("ctrl control", &ctrlpair_ctrl);
        print_stats_line("ctrl negative", &ctrlpair_neg);
        print_stats_line("ctrl positive", &ctrlpair_pos);
        printf("    pos-control delta = %.3Lf cycles per %d victim rounds\n",
               ctrlpair_pos.mean - ctrlpair_ctrl.mean, batch_reps);
        printf("    pos-negative delta = %.3Lf cycles per %d victim rounds\n",
               ctrlpair_pos.mean - ctrlpair_neg.mean, batch_reps);

        /* [NEW WITNESS CODE BLOCK 3 BEGIN]
         * Same witness idea as block 2, but on the RET victim path.
         */
        {
            uint64_t *w_c0 = calloc((size_t)spec_samples, sizeof(*w_c0));
            uint64_t *w_c1 = calloc((size_t)spec_samples, sizeof(*w_c1));
            uint64_t *w_cw = calloc((size_t)spec_samples, sizeof(*w_cw));
            uint64_t *w_n0 = calloc((size_t)spec_samples, sizeof(*w_n0));
            uint64_t *w_n1 = calloc((size_t)spec_samples, sizeof(*w_n1));
            uint64_t *w_nw = calloc((size_t)spec_samples, sizeof(*w_nw));
            uint64_t *w_p0 = calloc((size_t)spec_samples, sizeof(*w_p0));
            uint64_t *w_p1 = calloc((size_t)spec_samples, sizeof(*w_p1));
            uint64_t *w_pw = calloc((size_t)spec_samples, sizeof(*w_pw));
            uint64_t *cw_c0 = calloc((size_t)spec_samples, sizeof(*cw_c0));
            uint64_t *cw_c1 = calloc((size_t)spec_samples, sizeof(*cw_c1));
            uint64_t *cw_cw = calloc((size_t)spec_samples, sizeof(*cw_cw));
            uint64_t *cw_n0 = calloc((size_t)spec_samples, sizeof(*cw_n0));
            uint64_t *cw_n1 = calloc((size_t)spec_samples, sizeof(*cw_n1));
            uint64_t *cw_nw = calloc((size_t)spec_samples, sizeof(*cw_nw));
            uint64_t *cw_p0 = calloc((size_t)spec_samples, sizeof(*cw_p0));
            uint64_t *cw_p1 = calloc((size_t)spec_samples, sizeof(*cw_p1));
            uint64_t *cw_pw = calloc((size_t)spec_samples, sizeof(*cw_pw));
            struct stats same_ctrl_w;
            struct stats same_neg_w;
            struct stats same_pos_w;
            struct stats ctrl_ctrl_w;
            struct stats ctrl_neg_w;
            struct stats ctrl_pos_w;

            if (!w_c0 || !w_c1 || !w_cw || !w_n0 || !w_n1 || !w_nw || !w_p0 || !w_p1 || !w_pw ||
                !cw_c0 || !cw_c1 || !cw_cw || !cw_n0 || !cw_n1 || !cw_nw || !cw_p0 || !cw_p1 || !cw_pw) {
                fprintf(stderr, "allocation failed in witness block 3\n");
                return 1;
            }

            run_alias_warmup(&ctx, spec_victim_ret_source_pp,
                             conf_pair, PRIME_LINE_COUNT,
                             conf_pair, PRIME_LINE_COUNT,
                             alias_warmup, train_reps, batch_reps);
            collect_alias_witness_batches(&ctx, spec_victim_ret_source_pp,
                                          conf_pair, PRIME_LINE_COUNT,
                                          ctx.pp.conf_lines[0], ctx.pp.conf_lines[1],
                                          spec_samples, train_reps, batch_reps,
                                          w_c0, w_c1, w_cw,
                                          w_n0, w_n1, w_nw,
                                          w_p0, w_p1, w_pw);
            same_ctrl_w = calc_stats(w_cw, spec_samples);
            same_neg_w = calc_stats(w_nw, spec_samples);
            same_pos_w = calc_stats(w_pw, spec_samples);

            run_alias_warmup(&ctx, spec_victim_ret_source_pp,
                             ctrl_pair, PRIME_LINE_COUNT,
                             ctrl_pair, PRIME_LINE_COUNT,
                             alias_warmup, train_reps, batch_reps);
            collect_alias_witness_batches(&ctx, spec_victim_ret_source_pp,
                                          ctrl_pair, PRIME_LINE_COUNT,
                                          ctx.pp.ctrl_lines[0], ctx.pp.ctrl_lines[1],
                                          spec_samples, train_reps, batch_reps,
                                          cw_c0, cw_c1, cw_cw,
                                          cw_n0, cw_n1, cw_nw,
                                          cw_p0, cw_p1, cw_pw);
            ctrl_ctrl_w = calc_stats(cw_cw, spec_samples);
            ctrl_neg_w = calc_stats(cw_nw, spec_samples);
            ctrl_pos_w = calc_stats(cw_pw, spec_samples);

            printf("  [witness=max(conf0,conf1)] same-set witness\n");
            print_stats_line("witness control", &same_ctrl_w);
            print_stats_line("witness negative", &same_neg_w);
            print_stats_line("witness positive", &same_pos_w);
            printf("    pos-control witness = %.3Lf cycles per %d victim rounds\n",
                   same_pos_w.mean - same_ctrl_w.mean, batch_reps);
            printf("    pos-negative witness = %.3Lf cycles per %d victim rounds\n",
                   same_pos_w.mean - same_neg_w.mean, batch_reps);
            printf("  [witness=max(ctrl0,ctrl1)] different-set witness\n");
            print_stats_line("ctrlw control", &ctrl_ctrl_w);
            print_stats_line("ctrlw negative", &ctrl_neg_w);
            print_stats_line("ctrlw positive", &ctrl_pos_w);
            printf("    pos-control witness = %.3Lf cycles per %d victim rounds\n",
                   ctrl_pos_w.mean - ctrl_ctrl_w.mean, batch_reps);
            printf("    pos-negative witness = %.3Lf cycles per %d victim rounds\n",
                   ctrl_pos_w.mean - ctrl_neg_w.mean, batch_reps);

            free(w_c0); free(w_c1); free(w_cw);
            free(w_n0); free(w_n1); free(w_nw);
            free(w_p0); free(w_p1); free(w_pw);
            free(cw_c0); free(cw_c1); free(cw_cw);
            free(cw_n0); free(cw_n1); free(cw_nw);
            free(cw_p0); free(cw_p1); free(cw_pw);
        }
        /* [NEW WITNESS CODE BLOCK 3 END] */
    }

    if (ctx.cache_fd >= 0)
        close(ctx.cache_fd);
    timer_close(&ctx.timer);
    return 0;
}
