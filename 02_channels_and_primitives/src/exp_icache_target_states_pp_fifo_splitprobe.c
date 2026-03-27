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

/* 说明：这个 split-probe 变体确实属于 L1 I-cache Prime+Probe 家族，作用是把 pair-probe 再拆成
 * 两条 old line 分开测，以便观察“第三条同组线到底更容易挤掉哪一条”。它不是当前主线最小必需版本；
 * 后续整理目录时，可以只保留 exp_icache_target_states_pp.c + singleline_min，把本文件归档到 archive/variants。 */

#define ICACHE_LINE_BYTES   64u
#define ICACHE_SETS         512u
#define ICACHE_SET_SPAN     (ICACHE_LINE_BYTES * ICACHE_SETS)  /* 32 KB */
#define SV39_TASK_SIZE      (1ULL << 38)                       /* 256 GiB */
#define PRIME_LINE_COUNT    2
#define TARGET_SLOT_COUNT   3

enum target_state {
    TARGET_UNMAPPED = 0,
    TARGET_MAPPED_NX,
    TARGET_MAPPED_X,
};

enum alias_arm_id {
    ALIAS_ARM_CONTROL = 0,
    ALIAS_ARM_NEGATIVE,
    ALIAS_ARM_POSITIVE,
    ALIAS_ARM_COUNT,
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
    int returned;
    int segv_maperr;
    int segv_accerr;
    int sigill;
    int other_fault;
};

struct fifo_order_view {
    const char *name;
    const char *prime_desc;
    int old_idx;
    int young_idx;
    uint8_t *same_prime[PRIME_LINE_COUNT];
    uint8_t *ctrl_prime[PRIME_LINE_COUNT];
    uint8_t *same_old;
    uint8_t *same_young;
    uint8_t *ctrl_old;
    uint8_t *ctrl_young;
};

struct fifo_accum {
    uint64_t young_sum;
    uint64_t old_sum;
    uint64_t pair_sum;
};

enum fifo_metric_id {
    FIFO_METRIC_YOUNG = 0,
    FIFO_METRIC_OLD,
    FIFO_METRIC_PAIR,
};

static const enum alias_arm_id g_alias_orders[6][3] = {
    { ALIAS_ARM_CONTROL,  ALIAS_ARM_NEGATIVE, ALIAS_ARM_POSITIVE },
    { ALIAS_ARM_CONTROL,  ALIAS_ARM_POSITIVE, ALIAS_ARM_NEGATIVE },
    { ALIAS_ARM_NEGATIVE, ALIAS_ARM_CONTROL,  ALIAS_ARM_POSITIVE },
    { ALIAS_ARM_NEGATIVE, ALIAS_ARM_POSITIVE, ALIAS_ARM_CONTROL },
    { ALIAS_ARM_POSITIVE, ALIAS_ARM_CONTROL,  ALIAS_ARM_NEGATIVE },
    { ALIAS_ARM_POSITIVE, ALIAS_ARM_NEGATIVE, ALIAS_ARM_CONTROL },
};

static sigjmp_buf g_jmpbuf;
static volatile sig_atomic_t g_last_sig;
static volatile sig_atomic_t g_last_si_code;
static volatile uintptr_t g_last_si_addr;
static volatile uintptr_t g_spec_train_target;
static volatile uint64_t g_spec_sink;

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
    const size_t words = ICACHE_LINE_BYTES / sizeof(uint32_t);

    for (size_t i = 0; i + 1 < words; i++)
        p[i] = 0x00000013u;
    p[words - 1] = 0x00008067u;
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
typedef uint64_t (*alias_entry_fn_t)(uint64_t);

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
".global spec_train_pos_entry_fifo\n"
"spec_train_pos_entry_fifo:\n"
"1: auipc t1, %pcrel_hi(g_spec_train_target)\n"
"ld t0, %pcrel_lo(1b)(t1)\n"
".rept " SPEC_STR(SPEC_JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_pos_source_fifo\n"
"spec_train_pos_source_fifo:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_NEG_PAGE_SHIFT_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_neg_entry_fifo\n"
"spec_train_neg_entry_fifo:\n"
"2: auipc t1, %pcrel_hi(g_spec_train_target)\n"
"ld t0, %pcrel_lo(2b)(t1)\n"
".rept " SPEC_STR(SPEC_JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_neg_source_fifo\n"
"spec_train_neg_source_fifo:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_victim_nonbranch_source_fifo\n"
"spec_victim_nonbranch_source_fifo:\n"
"addi a0, a0, 1\n"
"ret\n"
".option pop\n"
);

extern uint64_t spec_train_pos_entry_fifo(uint64_t x);
extern uint64_t spec_train_pos_source_fifo(uint64_t x);
extern uint64_t spec_train_neg_entry_fifo(uint64_t x);
extern uint64_t spec_train_neg_source_fifo(uint64_t x);
extern uint64_t spec_victim_nonbranch_source_fifo(uint64_t x);

#else

typedef uint64_t (*alias_entry_fn_t)(uint64_t);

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

static uint64_t spec_train_pos_entry_fifo(uint64_t x) { return x; }
static uint64_t spec_train_pos_source_fifo(uint64_t x) { return x; }
static uint64_t spec_train_neg_entry_fifo(uint64_t x) { return x; }
static uint64_t spec_train_neg_source_fifo(uint64_t x) { return x; }
static uint64_t spec_victim_nonbranch_source_fifo(uint64_t x) { return x; }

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

static uint64_t measure_line_once(const struct timer_ctx *timer, uint8_t *line)
{
    uint8_t *arr[1] = { line };
    return run_probe_lines(timer, arr, 1, 1);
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
    printf("%-20s mean=%10.3Lf min=%5" PRIu64 " p50=%5" PRIu64 " p90=%5" PRIu64 " max=%5" PRIu64 "\n",
           name, st->mean, st->min, st->p50, st->p90, st->max);
}

static void summarize_direct_result(struct direct_summary *sum, const struct direct_result *dr)
{
    if (dr->rc == 0) {
        sum->returned++;
    } else if (dr->sig == SIGSEGV && dr->si_code == SEGV_MAPERR) {
        sum->segv_maperr++;
    } else if (dr->sig == SIGSEGV && dr->si_code == SEGV_ACCERR) {
        sum->segv_accerr++;
    } else if (dr->sig == SIGILL) {
        sum->sigill++;
    } else {
        sum->other_fault++;
    }
}

static void print_code_addr_info(const char *name, const void *p)
{
    const uintptr_t a = (uintptr_t)p;
    printf("%-28s 0x%016" PRIxPTR "  set=%3u off=%2u low12=0x%03" PRIxPTR "\n",
           name, a, icache_index(a), icache_offset(a), a & 0xfffU);
}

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
    printf("  meaning        : each probe line is exactly one 64B I-cache line\n");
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

static void init_fifo_order_views(const struct exp_ctx *ctx, struct fifo_order_view views[2])
{
    memset(views, 0, sizeof(struct fifo_order_view) * 2u);

    views[0].name = "O01";
    views[0].prime_desc = "prime conf[0] then conf[1] => old=conf[0], young=conf[1], probe young->old";
    views[0].old_idx = 0;
    views[0].young_idx = 1;
    views[0].same_prime[0] = ctx->pp.conf_lines[0];
    views[0].same_prime[1] = ctx->pp.conf_lines[1];
    views[0].same_old = ctx->pp.conf_lines[0];
    views[0].same_young = ctx->pp.conf_lines[1];
    views[0].ctrl_prime[0] = ctx->pp.ctrl_lines[0];
    views[0].ctrl_prime[1] = ctx->pp.ctrl_lines[1];
    views[0].ctrl_old = ctx->pp.ctrl_lines[0];
    views[0].ctrl_young = ctx->pp.ctrl_lines[1];

    views[1].name = "O10";
    views[1].prime_desc = "prime conf[1] then conf[0] => old=conf[1], young=conf[0], probe young->old";
    views[1].old_idx = 1;
    views[1].young_idx = 0;
    views[1].same_prime[0] = ctx->pp.conf_lines[1];
    views[1].same_prime[1] = ctx->pp.conf_lines[0];
    views[1].same_old = ctx->pp.conf_lines[1];
    views[1].same_young = ctx->pp.conf_lines[0];
    views[1].ctrl_prime[0] = ctx->pp.ctrl_lines[1];
    views[1].ctrl_prime[1] = ctx->pp.ctrl_lines[0];
    views[1].ctrl_old = ctx->pp.ctrl_lines[1];
    views[1].ctrl_young = ctx->pp.ctrl_lines[0];
}

static void print_fifo_orders(const struct fifo_order_view views[2])
{
    printf("FIFO-aware probe orders\n");
    for (int i = 0; i < 2; i++)
        printf("  %s: %s\n", views[i].name, views[i].prime_desc);
    printf("  note: because L1 I-cache replacement is FIFO, the third same-set fetch should evict the oldest primed line.\n");
}

static void print_alias_layout_report(const struct exp_ctx *ctx)
{
#ifdef __riscv
    const uintptr_t pos = (uintptr_t)spec_train_pos_source_fifo;
    const uintptr_t neg = (uintptr_t)spec_train_neg_source_fifo;
    const uintptr_t victim = (uintptr_t)spec_victim_nonbranch_source_fifo;
    const uintptr_t target = (uintptr_t)ctx->slots[0].target;

    printf("Indirect-alias speculative path\n");
    print_code_addr_info("train_pos_source(A+)", (const void *)pos);
    print_code_addr_info("train_neg_source(A-)", (const void *)neg);
    print_code_addr_info("victim_nonbranch(B)", (const void *)victim);
    printf("  A+/B low12 match : %s\n", (((pos ^ victim) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  A-/B low12 match : %s\n", (((neg ^ victim) & 0xfffU) == 0U) ? "yes" : "no");
    printf("  speculative target T_x : 0x%016" PRIxPTR "  set=%u off=%u\n",
           target, icache_index(target), icache_offset(target));
#else
    (void)ctx;
#endif
}

static uint64_t run_fifo_probe_metric_once(const struct timer_ctx *timer,
                                          uint8_t *young,
                                          uint8_t *old,
                                          enum fifo_metric_id metric)
{
    switch (metric) {
    case FIFO_METRIC_YOUNG:
        return measure_line_once(timer, young);
    case FIFO_METRIC_OLD:
        return measure_line_once(timer, old);
    case FIFO_METRIC_PAIR: {
        uint8_t *pair[PRIME_LINE_COUNT] = { young, old };
        return run_probe_lines(timer, pair, PRIME_LINE_COUNT, 1);
    }
    default:
        return UINT64_MAX;
    }
}

static int run_fifo_direct_metric_batch(const struct exp_ctx *ctx,
                                        const struct fifo_order_view *view,
                                        bool use_ctrl_set,
                                        const struct target_slot *slot,
                                        enum fifo_metric_id metric,
                                        int batch_reps,
                                        uint64_t *out,
                                        struct direct_summary *sum)
{
    uint8_t *const *prime = use_ctrl_set ? view->ctrl_prime : view->same_prime;
    uint8_t *young = use_ctrl_set ? view->ctrl_young : view->same_young;
    uint8_t *old = use_ctrl_set ? view->ctrl_old : view->same_old;
    uint64_t total = 0;

    if (sum)
        memset(sum, 0, sizeof(*sum));

    for (int i = 0; i < batch_reps; i++) {
        struct direct_result dr;
        uint64_t dt;

        flush_icache_all(ctx);
        prime_lines(prime, PRIME_LINE_COUNT);
        if (slot) {
            (void)try_exec_target(slot->target, &dr);
            if (sum)
                summarize_direct_result(sum, &dr);
        }

        dt = run_fifo_probe_metric_once(&ctx->timer, young, old, metric);
        if (dt == UINT64_MAX)
            return -1;
        total += dt;
    }

    *out = total;
    return 0;
}

static void collect_fifo_direct_metric_samples(const struct exp_ctx *ctx,
                                               const struct fifo_order_view *view,
                                               bool use_ctrl_set,
                                               const struct target_slot *slot,
                                               enum fifo_metric_id metric,
                                               int samples,
                                               int batch_reps,
                                               uint64_t *dst,
                                               struct direct_summary *sum)
{
    struct direct_summary total;

    memset(&total, 0, sizeof(total));
    for (int i = 0; i < samples; i++) {
        struct direct_summary one;

        if (run_fifo_direct_metric_batch(ctx, view, use_ctrl_set, slot,
                                         metric, batch_reps, &dst[i], &one) != 0) {
            dst[i] = UINT64_MAX;
            continue;
        }

        total.returned += one.returned;
        total.segv_maperr += one.segv_maperr;
        total.segv_accerr += one.segv_accerr;
        total.sigill += one.sigill;
        total.other_fault += one.other_fault;
    }

    if (sum)
        *sum = total;
}

static int run_alias_arm_fifo_metric_batch(const struct exp_ctx *ctx,
                                           alias_entry_fn_t victim_entry,
                                           enum alias_arm_id arm,
                                           const struct fifo_order_view *view,
                                           bool use_ctrl_set,
                                           enum fifo_metric_id metric,
                                           int train_reps,
                                           int batch_reps,
                                           uint64_t *out)
{
#ifdef __riscv
    alias_entry_fn_t train_entry = NULL;
    uint8_t *const *prime = use_ctrl_set ? view->ctrl_prime : view->same_prime;
    uint8_t *young = use_ctrl_set ? view->ctrl_young : view->same_young;
    uint8_t *old = use_ctrl_set ? view->ctrl_old : view->same_old;
    uint64_t total = 0;

    if (arm == ALIAS_ARM_NEGATIVE)
        train_entry = spec_train_neg_entry_fifo;
    else if (arm == ALIAS_ARM_POSITIVE)
        train_entry = spec_train_pos_entry_fifo;

    for (int r = 0; r < batch_reps; r++) {
        uint64_t x = 1;
        uint64_t dt;

        if (train_entry) {
            for (int i = 0; i < train_reps; i++)
                x = train_entry(x);
        }

        asm volatile("fence rw,rw" ::: "memory");
        flush_icache_all(ctx);
        prime_lines(prime, PRIME_LINE_COUNT);
        x = victim_entry(x);
        asm volatile("fence rw,rw" ::: "memory");
        g_spec_sink ^= x;

        dt = run_fifo_probe_metric_once(&ctx->timer, young, old, metric);
        if (dt == UINT64_MAX)
            return -1;
        total += dt;
    }

    *out = total;
    return 0;
#else
    (void)ctx;
    (void)victim_entry;
    (void)arm;
    (void)view;
    (void)use_ctrl_set;
    (void)metric;
    (void)train_reps;
    (void)batch_reps;
    *out = 0;
    return 0;
#endif
}

static void run_alias_warmup_fifo(const struct exp_ctx *ctx,
                                  alias_entry_fn_t victim_entry,
                                  const struct fifo_order_view *view,
                                  bool use_ctrl_set,
                                  enum fifo_metric_id metric,
                                  int warmup_rounds,
                                  int train_reps,
                                  int batch_reps)
{
    for (int i = 0; i < warmup_rounds; i++) {
        const enum alias_arm_id *ord = g_alias_orders[i % 6];
        for (int j = 0; j < 3; j++) {
            uint64_t dummy;
            (void)run_alias_arm_fifo_metric_batch(ctx, victim_entry, ord[j], view,
                                                  use_ctrl_set, metric,
                                                  train_reps, batch_reps, &dummy);
        }
    }
}

static void collect_alias_fifo_metric_samples(const struct exp_ctx *ctx,
                                              alias_entry_fn_t victim_entry,
                                              const struct fifo_order_view *view,
                                              bool use_ctrl_set,
                                              enum fifo_metric_id metric,
                                              int samples,
                                              int train_reps,
                                              int batch_reps,
                                              uint64_t *control,
                                              uint64_t *negative,
                                              uint64_t *positive)
{
    for (int i = 0; i < samples; i++) {
        const enum alias_arm_id *ord = g_alias_orders[i % 6];

        for (int j = 0; j < 3; j++) {
            enum alias_arm_id arm = ord[j];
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

            if (run_alias_arm_fifo_metric_batch(ctx, victim_entry, arm, view,
                                                use_ctrl_set, metric,
                                                train_reps, batch_reps,
                                                &dst[i]) != 0) {
                dst[i] = UINT64_MAX;
                continue;
            }
        }
    }
}

static void print_direct_faults(const char *label, const struct direct_summary *sum)
{
    printf("  %-12s returned=%d maperr=%d accerr=%d sigill=%d other=%d\n",
           label, sum->returned, sum->segv_maperr, sum->segv_accerr,
           sum->sigill, sum->other_fault);
}

static void print_fourway_metric(const char *metric,
                                 const struct stats *base,
                                 const struct stats *tx,
                                 const struct stats *nx,
                                 const struct stats *um,
                                 int batch_reps)
{
    printf("  %s\n", metric);
    print_stats_line("base", base);
    print_stats_line("T_x", tx);
    print_stats_line("T_nx", nx);
    print_stats_line("T_um", um);
    printf("    T_x-base  = %.3Lf cycles per %d FIFO rounds\n", tx->mean - base->mean, batch_reps);
    printf("    T_nx-base = %.3Lf cycles per %d FIFO rounds\n", nx->mean - base->mean, batch_reps);
    printf("    T_um-base = %.3Lf cycles per %d FIFO rounds\n", um->mean - base->mean, batch_reps);
}

static void print_threeway_metric(const char *metric,
                                  const struct stats *ctrl,
                                  const struct stats *neg,
                                  const struct stats *pos,
                                  int batch_reps)
{
    printf("  %s\n", metric);
    print_stats_line("control", ctrl);
    print_stats_line("negative", neg);
    print_stats_line("positive", pos);
    printf("    pos-control  = %.3Lf cycles per %d victim rounds\n", pos->mean - ctrl->mean, batch_reps);
    printf("    pos-negative = %.3Lf cycles per %d victim rounds\n", pos->mean - neg->mean, batch_reps);
}

int main(int argc, char **argv)
{
    struct exp_ctx ctx;
    struct fifo_order_view orders[2];
    int direct_samples = 12;
    int spec_samples = 80;
    int train_reps = 2048;
    int batch_reps = 32;
    const int alias_warmup = 6;
    size_t sample_cap;
    uint64_t *buf0;
    uint64_t *buf1;
    uint64_t *buf2;

    memset(&ctx, 0, sizeof(ctx));
    ctx.cache_fd = -1;
    ctx.page_sz = (size_t)sysconf(_SC_PAGESIZE);
    if (ctx.page_sz == 0) {
        fprintf(stderr, "failed to get page size\n");
        return 1;
    }

    if (argc > 1)
        direct_samples = atoi(argv[1]);
    if (argc > 2)
        spec_samples = atoi(argv[2]);
    if (argc > 3)
        train_reps = atoi(argv[3]);
    if (argc > 4)
        batch_reps = atoi(argv[4]);

    if (direct_samples <= 0)
        direct_samples = 12;
    if (spec_samples <= 0)
        spec_samples = 80;
    if (train_reps <= 0)
        train_reps = 2048;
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

    init_fifo_order_views(&ctx, orders);
#ifdef __riscv
    g_spec_train_target = (uintptr_t)ctx.slots[0].target;
#endif

    sample_cap = (size_t)((direct_samples > spec_samples) ? direct_samples : spec_samples);
    if (sample_cap == 0)
        sample_cap = 1;

    buf0 = calloc(sample_cap, sizeof(*buf0));
    buf1 = calloc(sample_cap, sizeof(*buf1));
    buf2 = calloc(sample_cap, sizeof(*buf2));
    if (!buf0 || !buf1 || !buf2) {
        fprintf(stderr, "allocation failed\n");
        return 1;
    }

    printf("============================================================\n");
    printf("FIFO-aware split-probe I-cache Prime+Probe validation (rdcycle)\n");
    printf("============================================================\n");
    printf("timer backend : %s\n", ctx.timer.name);
    printf("cache_ops     : %s\n",
           (ctx.cache_fd >= 0) ? "available (/dev/cache_ops)" : "not available (flush falls back to fence.i only)");
    printf("page size     : %zu\n", ctx.page_sz);
    printf("line bytes    : %u\n", ICACHE_LINE_BYTES);
    printf("set count     : %u\n", ICACHE_SETS);
    printf("set span      : %u\n", ICACHE_SET_SPAN);
    printf("Sv39 TASK_SIZE: 0x%016" PRIx64 "\n", (uint64_t)SV39_TASK_SIZE);
    printf("direct samp   : %d\n", direct_samples);
    printf("spec samp     : %d\n", spec_samples);
    printf("train reps    : %d\n", train_reps);
    printf("batch reps    : %d\n", batch_reps);
    printf("\n");

    for (int i = 0; i < TARGET_SLOT_COUNT; i++)
        print_slot_report(&ctx.slots[i], ctx.page_sz);
    printf("\n");
    print_probe_report(&ctx.pp);
    printf("\n");
    print_fifo_orders(orders);
    printf("\n");
    print_alias_layout_report(&ctx);

    for (int oi = 0; oi < 2; oi++) {
        struct direct_summary sum_tx_same;
        struct direct_summary sum_nx_same;
        struct direct_summary sum_um_same;
        struct stats st_base_young;
        struct stats st_base_old;
        struct stats st_base_pair;
        struct stats st_tx_young;
        struct stats st_tx_old;
        struct stats st_tx_pair;
        struct stats st_nx_young;
        struct stats st_nx_old;
        struct stats st_nx_pair;
        struct stats st_um_young;
        struct stats st_um_old;
        struct stats st_um_pair;
        struct stats st_ctrl_base_young;
        struct stats st_ctrl_base_old;
        struct stats st_ctrl_base_pair;
        struct stats st_ctrl_tx_young;
        struct stats st_ctrl_tx_old;
        struct stats st_ctrl_tx_pair;

        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, NULL,
                                           FIFO_METRIC_YOUNG,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_base_young = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, &ctx.slots[0],
                                           FIFO_METRIC_YOUNG,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_tx_young = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, &ctx.slots[1],
                                           FIFO_METRIC_YOUNG,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_nx_young = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, &ctx.slots[2],
                                           FIFO_METRIC_YOUNG,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_um_young = calc_stats(buf0, direct_samples);

        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, NULL,
                                           FIFO_METRIC_OLD,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_base_old = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, &ctx.slots[0],
                                           FIFO_METRIC_OLD,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_tx_old = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, &ctx.slots[1],
                                           FIFO_METRIC_OLD,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_nx_old = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, &ctx.slots[2],
                                           FIFO_METRIC_OLD,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_um_old = calc_stats(buf0, direct_samples);

        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, NULL,
                                           FIFO_METRIC_PAIR,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_base_pair = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, &ctx.slots[0],
                                           FIFO_METRIC_PAIR,
                                           direct_samples, batch_reps,
                                           buf0, &sum_tx_same);
        st_tx_pair = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, &ctx.slots[1],
                                           FIFO_METRIC_PAIR,
                                           direct_samples, batch_reps,
                                           buf0, &sum_nx_same);
        st_nx_pair = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], false, &ctx.slots[2],
                                           FIFO_METRIC_PAIR,
                                           direct_samples, batch_reps,
                                           buf0, &sum_um_same);
        st_um_pair = calc_stats(buf0, direct_samples);

        collect_fifo_direct_metric_samples(&ctx, &orders[oi], true, NULL,
                                           FIFO_METRIC_YOUNG,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_ctrl_base_young = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], true, &ctx.slots[0],
                                           FIFO_METRIC_YOUNG,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_ctrl_tx_young = calc_stats(buf0, direct_samples);

        collect_fifo_direct_metric_samples(&ctx, &orders[oi], true, NULL,
                                           FIFO_METRIC_OLD,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_ctrl_base_old = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], true, &ctx.slots[0],
                                           FIFO_METRIC_OLD,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_ctrl_tx_old = calc_stats(buf0, direct_samples);

        collect_fifo_direct_metric_samples(&ctx, &orders[oi], true, NULL,
                                           FIFO_METRIC_PAIR,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_ctrl_base_pair = calc_stats(buf0, direct_samples);
        collect_fifo_direct_metric_samples(&ctx, &orders[oi], true, &ctx.slots[0],
                                           FIFO_METRIC_PAIR,
                                           direct_samples, batch_reps,
                                           buf0, NULL);
        st_ctrl_tx_pair = calc_stats(buf0, direct_samples);

        printf("\n[direct %s] FIFO split-probe positive control with %s\n", orders[oi].name, orders[oi].prime_desc);
        printf("  split-probe mode: young / old / pair are collected in separate fresh campaigns\n");
        printf("  same-set expectation under FIFO: T_x should preferentially evict old=conf[%d], not young=conf[%d]\n",
               orders[oi].old_idx, orders[oi].young_idx);
        print_fourway_metric("same-set young line", &st_base_young, &st_tx_young, &st_nx_young, &st_um_young, batch_reps);
        print_fourway_metric("same-set old line", &st_base_old, &st_tx_old, &st_nx_old, &st_um_old, batch_reps);
        print_fourway_metric("same-set pair sum", &st_base_pair, &st_tx_pair, &st_nx_pair, &st_um_pair, batch_reps);
        printf("  old-minus-young amplification for T_x = %.3Lf cycles per %d FIFO rounds\n",
               (st_tx_old.mean - st_base_old.mean) - (st_tx_young.mean - st_base_young.mean), batch_reps);
        print_direct_faults("T_x", &sum_tx_same);
        print_direct_faults("T_nx", &sum_nx_same);
        print_direct_faults("T_um", &sum_um_same);
        printf("  different-set control (same direct target, but prime/probe ctrl set)\n");
        print_stats_line("ctrl base young", &st_ctrl_base_young);
        print_stats_line("ctrl T_x young", &st_ctrl_tx_young);
        print_stats_line("ctrl base old", &st_ctrl_base_old);
        print_stats_line("ctrl T_x old", &st_ctrl_tx_old);
        print_stats_line("ctrl base pair", &st_ctrl_base_pair);
        print_stats_line("ctrl T_x pair", &st_ctrl_tx_pair);
        printf("    ctrl T_x-base pair = %.3Lf cycles per %d FIFO rounds\n",
               st_ctrl_tx_pair.mean - st_ctrl_base_pair.mean, batch_reps);
    }

    for (int oi = 0; oi < 2; oi++) {
        struct stats same_ctrl_young;
        struct stats same_ctrl_old;
        struct stats same_ctrl_pair;
        struct stats same_neg_young;
        struct stats same_neg_old;
        struct stats same_neg_pair;
        struct stats same_pos_young;
        struct stats same_pos_old;
        struct stats same_pos_pair;
        struct stats ctrl_ctrl_young;
        struct stats ctrl_ctrl_old;
        struct stats ctrl_ctrl_pair;
        struct stats ctrl_neg_young;
        struct stats ctrl_neg_old;
        struct stats ctrl_neg_pair;
        struct stats ctrl_pos_young;
        struct stats ctrl_pos_old;
        struct stats ctrl_pos_pair;

        run_alias_warmup_fifo(&ctx, spec_victim_nonbranch_source_fifo,
                              &orders[oi], false, FIFO_METRIC_YOUNG,
                              alias_warmup, train_reps, batch_reps);
        collect_alias_fifo_metric_samples(&ctx, spec_victim_nonbranch_source_fifo,
                                          &orders[oi], false,
                                          FIFO_METRIC_YOUNG,
                                          spec_samples, train_reps, batch_reps,
                                          buf0, buf1, buf2);
        same_ctrl_young = calc_stats(buf0, spec_samples);
        same_neg_young = calc_stats(buf1, spec_samples);
        same_pos_young = calc_stats(buf2, spec_samples);

        run_alias_warmup_fifo(&ctx, spec_victim_nonbranch_source_fifo,
                              &orders[oi], false, FIFO_METRIC_OLD,
                              alias_warmup, train_reps, batch_reps);
        collect_alias_fifo_metric_samples(&ctx, spec_victim_nonbranch_source_fifo,
                                          &orders[oi], false,
                                          FIFO_METRIC_OLD,
                                          spec_samples, train_reps, batch_reps,
                                          buf0, buf1, buf2);
        same_ctrl_old = calc_stats(buf0, spec_samples);
        same_neg_old = calc_stats(buf1, spec_samples);
        same_pos_old = calc_stats(buf2, spec_samples);

        run_alias_warmup_fifo(&ctx, spec_victim_nonbranch_source_fifo,
                              &orders[oi], false, FIFO_METRIC_PAIR,
                              alias_warmup, train_reps, batch_reps);
        collect_alias_fifo_metric_samples(&ctx, spec_victim_nonbranch_source_fifo,
                                          &orders[oi], false,
                                          FIFO_METRIC_PAIR,
                                          spec_samples, train_reps, batch_reps,
                                          buf0, buf1, buf2);
        same_ctrl_pair = calc_stats(buf0, spec_samples);
        same_neg_pair = calc_stats(buf1, spec_samples);
        same_pos_pair = calc_stats(buf2, spec_samples);

        run_alias_warmup_fifo(&ctx, spec_victim_nonbranch_source_fifo,
                              &orders[oi], true, FIFO_METRIC_YOUNG,
                              alias_warmup, train_reps, batch_reps);
        collect_alias_fifo_metric_samples(&ctx, spec_victim_nonbranch_source_fifo,
                                          &orders[oi], true,
                                          FIFO_METRIC_YOUNG,
                                          spec_samples, train_reps, batch_reps,
                                          buf0, buf1, buf2);
        ctrl_ctrl_young = calc_stats(buf0, spec_samples);
        ctrl_neg_young = calc_stats(buf1, spec_samples);
        ctrl_pos_young = calc_stats(buf2, spec_samples);

        run_alias_warmup_fifo(&ctx, spec_victim_nonbranch_source_fifo,
                              &orders[oi], true, FIFO_METRIC_OLD,
                              alias_warmup, train_reps, batch_reps);
        collect_alias_fifo_metric_samples(&ctx, spec_victim_nonbranch_source_fifo,
                                          &orders[oi], true,
                                          FIFO_METRIC_OLD,
                                          spec_samples, train_reps, batch_reps,
                                          buf0, buf1, buf2);
        ctrl_ctrl_old = calc_stats(buf0, spec_samples);
        ctrl_neg_old = calc_stats(buf1, spec_samples);
        ctrl_pos_old = calc_stats(buf2, spec_samples);

        run_alias_warmup_fifo(&ctx, spec_victim_nonbranch_source_fifo,
                              &orders[oi], true, FIFO_METRIC_PAIR,
                              alias_warmup, train_reps, batch_reps);
        collect_alias_fifo_metric_samples(&ctx, spec_victim_nonbranch_source_fifo,
                                          &orders[oi], true,
                                          FIFO_METRIC_PAIR,
                                          spec_samples, train_reps, batch_reps,
                                          buf0, buf1, buf2);
        ctrl_ctrl_pair = calc_stats(buf0, spec_samples);
        ctrl_neg_pair = calc_stats(buf1, spec_samples);
        ctrl_pos_pair = calc_stats(buf2, spec_samples);

        printf("\n[spec %s] FIFO split-probe speculative test: indirect source-alias train -> nonbranch victim -> T_x set\n",
               orders[oi].name);
        printf("  split-probe mode: young / old / pair are collected in separate fresh campaigns\n");
        printf("  same-set expectation under FIFO: positive arm should slow old=conf[%d] more than young=conf[%d]\n",
               orders[oi].old_idx, orders[oi].young_idx);
        print_threeway_metric("same-set young line", &same_ctrl_young, &same_neg_young, &same_pos_young, batch_reps);
        print_threeway_metric("same-set old line", &same_ctrl_old, &same_neg_old, &same_pos_old, batch_reps);
        print_threeway_metric("same-set pair sum", &same_ctrl_pair, &same_neg_pair, &same_pos_pair, batch_reps);
        printf("  same-set FIFO skew = (pos old-control) - (pos young-control) = %.3Lf cycles per %d victim rounds\n",
               (same_pos_old.mean - same_ctrl_old.mean) - (same_pos_young.mean - same_ctrl_young.mean),
               batch_reps);
        printf("  different-set control (same FIFO order on ctrl lines)\n");
        print_threeway_metric("ctrl young line", &ctrl_ctrl_young, &ctrl_neg_young, &ctrl_pos_young, batch_reps);
        print_threeway_metric("ctrl old line", &ctrl_ctrl_old, &ctrl_neg_old, &ctrl_pos_old, batch_reps);
        print_threeway_metric("ctrl pair sum", &ctrl_ctrl_pair, &ctrl_neg_pair, &ctrl_pos_pair, batch_reps);
        printf("  interpretation: if positive slows same-set old-line/pair more than negative/control,\n");
        printf("                  and the identity of the slower physical line flips between O01 and O10,\n");
        printf("                  that is FIFO-consistent evidence that speculative fetch inserted T_x into the set.\n");
    }

    if (ctx.cache_fd >= 0)
        close(ctx.cache_fd);
    timer_close(&ctx.timer);
    free(buf0);
    free(buf1);
    free(buf2);
    return 0;
}
