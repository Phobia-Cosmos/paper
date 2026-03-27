#define _GNU_SOURCE

#include "cache_ops_abi.h"
#include "timer_backend.h"

#include <errno.h>
#include <fcntl.h>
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
#define ICACHE_SET_SPAN     (ICACHE_LINE_BYTES * ICACHE_SETS)
#define TARGET_SLOT_COUNT   3
#define PRIME_LINE_COUNT    2
#define WARMUP_ROUNDS       6

enum prep_mode {
    PREP_AUTO = 0,
    PREP_CACHEOPS_IALL,
    PREP_FENCE_I_ONLY,
    PREP_ICACHE_IVA,
};

enum target_state {
    TARGET_UNMAPPED = 0,
    TARGET_MAPPED_NX,
    TARGET_MAPPED_X,
};

enum alias_arm_id {
    ALIAS_ARM_CONTROL = 0,
    ALIAS_ARM_NEGATIVE,
    ALIAS_ARM_POSITIVE,
};

struct target_slot {
    enum target_state state;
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
    enum prep_mode prep_mode;
    struct timer_ctx timer;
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
static volatile uintptr_t g_spec_train_target;
static volatile uint64_t g_spec_sink;

static unsigned icache_index(uintptr_t addr)
{
    return (unsigned)((addr >> 6) & (ICACHE_SETS - 1u));
}

static unsigned offset_for_index(uintptr_t base, unsigned desired_idx)
{
    const unsigned base_idx = icache_index(base);
    const unsigned delta = (desired_idx - base_idx) & (ICACHE_SETS - 1u);
    return delta * ICACHE_LINE_BYTES;
}

static const char *prep_mode_name(enum prep_mode mode)
{
    switch (mode) {
    case PREP_AUTO: return "auto";
    case PREP_CACHEOPS_IALL: return "cacheops";
    case PREP_FENCE_I_ONLY: return "fence_i";
    case PREP_ICACHE_IVA: return "icache_iva";
    default: return "unknown";
    }
}

static int parse_timer_backend_arg(const char *s, bool *use_auto,
                                   enum timer_backend *backend)
{
    if (!s || !use_auto || !backend)
        return -1;
    if (strcmp(s, "auto") == 0) {
        *use_auto = true;
        *backend = TIMER_RDCYCLE;
        return 0;
    }
    *use_auto = false;
    if (strcmp(s, "rdcycle") == 0) {
        *backend = TIMER_RDCYCLE;
        return 0;
    }
    if (strcmp(s, "rdinstret") == 0) {
        *backend = TIMER_RDINSTRET;
        return 0;
    }
    if (strcmp(s, "perf") == 0 || strcmp(s, "perf_cycles") == 0) {
        *backend = TIMER_PERF_CYCLES;
        return 0;
    }
    if (strcmp(s, "rdtime") == 0) {
        *backend = TIMER_RDTIME;
        return 0;
    }
    if (strcmp(s, "clock") == 0 || strcmp(s, "clock_raw") == 0) {
        *backend = TIMER_CLOCK_MONO_RAW;
        return 0;
    }
    return -1;
}

static int parse_prep_mode_arg(const char *s, enum prep_mode *mode)
{
    if (!s || !mode)
        return -1;
    if (strcmp(s, "auto") == 0) {
        *mode = PREP_AUTO;
        return 0;
    }
    if (strcmp(s, "cacheops") == 0) {
        *mode = PREP_CACHEOPS_IALL;
        return 0;
    }
    if (strcmp(s, "fence_i") == 0) {
        *mode = PREP_FENCE_I_ONLY;
        return 0;
    }
    if (strcmp(s, "icache_iva") == 0) {
        *mode = PREP_ICACHE_IVA;
        return 0;
    }
    return -1;
}

static int open_cache_ops(void)
{
    const int fd = open("/dev/cache_ops", O_RDWR);
    return (fd >= 0) ? fd : -1;
}

static sigjmp_buf g_cacheop_jmp;
static volatile sig_atomic_t g_cacheop_signal;

static void cacheop_fault_handler(int sig)
{
    g_cacheop_signal = sig;
    siglongjmp(g_cacheop_jmp, 1);
}

#ifdef __riscv
static inline void user_icache_iva(void *addr)
{
    register uintptr_t a0 asm("a0") = (uintptr_t)addr;
    asm volatile(".word 0x0305000b" : : "r"(a0) : "memory");
}

static inline void user_fence_i(void)
{
    asm volatile("fence.i" ::: "memory");
}
#else
static inline void user_icache_iva(void *addr) { (void)addr; }
static inline void user_fence_i(void) {}
#endif

static int run_icache_iva_safely(void *addr)
{
#ifndef __riscv
    (void)addr;
    errno = ENOTSUP;
    return -1;
#else
    struct sigaction sa, old_ill, old_segv, old_bus;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = cacheop_fault_handler;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGILL, &sa, &old_ill) != 0)
        return -1;
    if (sigaction(SIGSEGV, &sa, &old_segv) != 0) {
        sigaction(SIGILL, &old_ill, NULL);
        return -1;
    }
    if (sigaction(SIGBUS, &sa, &old_bus) != 0) {
        sigaction(SIGILL, &old_ill, NULL);
        sigaction(SIGSEGV, &old_segv, NULL);
        return -1;
    }

    g_cacheop_signal = 0;
    if (sigsetjmp(g_cacheop_jmp, 1) == 0) {
        user_icache_iva(addr);
        user_fence_i();
        sigaction(SIGILL, &old_ill, NULL);
        sigaction(SIGSEGV, &old_segv, NULL);
        sigaction(SIGBUS, &old_bus, NULL);
        return 0;
    }

    sigaction(SIGILL, &old_ill, NULL);
    sigaction(SIGSEGV, &old_segv, NULL);
    sigaction(SIGBUS, &old_bus, NULL);
    errno = (g_cacheop_signal == SIGILL) ? EPERM : EFAULT;
    return -1;
#endif
}

static void flush_icache_all(const struct exp_ctx *ctx)
{
    enum prep_mode mode = ctx->prep_mode;

    if (mode == PREP_AUTO)
        mode = (ctx->cache_fd >= 0) ? PREP_CACHEOPS_IALL : PREP_FENCE_I_ONLY;

    switch (mode) {
    case PREP_CACHEOPS_IALL:
        if (ctx->cache_fd >= 0)
            (void)ioctl(ctx->cache_fd, CACHE_OP_ICACHE_IALL, 0);
        user_fence_i();
        return;
    case PREP_ICACHE_IVA: {
        void *targets[] = {
            ctx->pp.conf_lines[0], ctx->pp.conf_lines[1],
            ctx->pp.ctrl_lines[0], ctx->pp.ctrl_lines[1],
            ctx->slots[0].target, ctx->slots[1].target,
        };
        for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); i++) {
            if (targets[i])
                (void)run_icache_iva_safely(targets[i]);
        }
        user_fence_i();
        return;
    }
    case PREP_FENCE_I_ONLY:
    case PREP_AUTO:
    default:
        user_fence_i();
        return;
    }
}

static void fault_handler(int sig, siginfo_t *si, void *opaque)
{
    (void)si;
    (void)opaque;
    g_last_sig = sig;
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

static int setup_target_window(struct exp_ctx *ctx)
{
    uint8_t *win;
    uint8_t *page_x;
    uint8_t *page_nx;
    uint8_t *page_um;

    ctx->target_window_len = ICACHE_SET_SPAN * TARGET_SLOT_COUNT;
    win = mmap(NULL, ctx->target_window_len, PROT_NONE,
               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (win == MAP_FAILED) {
        perror("mmap target_window");
        return -1;
    }
    ctx->target_window = win;

    page_x = win + 0 * ICACHE_SET_SPAN;
    page_nx = win + 1 * ICACHE_SET_SPAN;
    page_um = win + 2 * ICACHE_SET_SPAN;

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

    if (mprotect(page_x, ctx->page_sz, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect page_x");
        return -1;
    }
    if (mprotect(page_nx, ctx->page_sz, PROT_READ) != 0) {
        perror("mprotect page_nx");
        return -1;
    }

    __builtin___clear_cache((char *)page_x, (char *)page_x + ICACHE_LINE_BYTES);
    __builtin___clear_cache((char *)page_nx, (char *)page_nx + ICACHE_LINE_BYTES);

    if (munmap(page_um, ctx->page_sz) != 0) {
        perror("munmap page_um");
        return -1;
    }

    ctx->slots[0].state = TARGET_MAPPED_X;
    ctx->slots[0].target = page_x;
    ctx->slots[1].state = TARGET_MAPPED_NX;
    ctx->slots[1].target = page_nx;
    ctx->slots[2].state = TARGET_UNMAPPED;
    ctx->slots[2].target = page_um;
    return 0;
}

static int setup_probe_bundle(struct exp_ctx *ctx)
{
    struct probe_bundle *pp = &ctx->pp;
    const unsigned target_idx = icache_index((uintptr_t)ctx->slots[0].target);
    const unsigned ctrl_idx = (target_idx + ICACHE_SETS / 2u) & (ICACHE_SETS - 1u);
    const size_t region_len = PRIME_LINE_COUNT * ICACHE_SET_SPAN;
    uint8_t *region = mmap(NULL, region_len, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (region == MAP_FAILED) {
        perror("mmap probe_bundle");
        return -1;
    }

    pp->region = region;
    pp->region_len = region_len;
    pp->target_idx = target_idx;
    pp->ctrl_idx = ctrl_idx;

    for (int i = 0; i < PRIME_LINE_COUNT; i++) {
        uint8_t *chunk = region + (size_t)i * ICACHE_SET_SPAN;
        const unsigned conf_off = offset_for_index((uintptr_t)chunk, target_idx);
        const unsigned ctrl_off = offset_for_index((uintptr_t)chunk, ctrl_idx);
        pp->conf_lines[i] = chunk + conf_off;
        pp->ctrl_lines[i] = chunk + ctrl_off;
        write_riscv_ret_line(pp->conf_lines[i]);
        write_riscv_ret_line(pp->ctrl_lines[i]);
    }

    if (mprotect(region, region_len, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect probe_bundle");
        return -1;
    }
    __builtin___clear_cache((char *)region, (char *)region + region_len);
    return 0;
}

#ifdef __riscv

typedef uint64_t (*alias_entry_fn_t)(uint64_t);

static int exec_line(void *addr)
{
    void (*fn)(void) = (void (*)(void))addr;
    fn();
    return 0;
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
".global spec_train_pos_entry_pp_min\n"
"spec_train_pos_entry_pp_min:\n"
"1: auipc t1, %pcrel_hi(g_spec_train_target)\n"
"ld t0, %pcrel_lo(1b)(t1)\n"
".rept " SPEC_STR(SPEC_JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_pos_source_pp_min\n"
"spec_train_pos_source_pp_min:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_NEG_PAGE_SHIFT_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_neg_entry_pp_min\n"
"spec_train_neg_entry_pp_min:\n"
"2: auipc t1, %pcrel_hi(g_spec_train_target)\n"
"ld t0, %pcrel_lo(2b)(t1)\n"
".rept " SPEC_STR(SPEC_JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_neg_source_pp_min\n"
"spec_train_neg_source_pp_min:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_victim_ret_source_pp_min\n"
"spec_victim_ret_source_pp_min:\n"
"jalr x0, x1, 0\n"
".option pop\n"
);

extern uint64_t spec_train_pos_entry_pp_min(uint64_t x);
extern uint64_t spec_train_neg_entry_pp_min(uint64_t x);
extern uint64_t spec_victim_ret_source_pp_min(uint64_t x);

#else

typedef uint64_t (*alias_entry_fn_t)(uint64_t);

static int exec_line(void *addr) { (void)addr; return -ENOSYS; }
static __attribute__((unused)) uint64_t spec_train_pos_entry_pp_min(uint64_t x) { return x; }
static __attribute__((unused)) uint64_t spec_train_neg_entry_pp_min(uint64_t x) { return x; }
static uint64_t spec_victim_ret_source_pp_min(uint64_t x) { return x; }

#endif

static int try_exec_target(void *addr)
{
    g_last_sig = 0;
    if (sigsetjmp(g_jmpbuf, 1) == 0)
        return exec_line(addr);
    return -EFAULT;
}

static void prime_lines(uint8_t *const *lines, int line_count)
{
    for (int i = 0; i < line_count; i++)
        (void)exec_line(lines[i]);
}

static uint64_t probe_one(const struct timer_ctx *timer, uint8_t *line)
{
    uint8_t *arr[1] = { line };
    const uint64_t t0 = timer_read(timer);
    for (int i = 0; i < 1; i++) {
        if (exec_line(arr[i]) != 0)
            return UINT64_MAX;
    }
    return timer_read(timer) - t0;
}

static uint64_t run_direct_batch(const struct exp_ctx *ctx,
                                 uint8_t *const *prime_set,
                                 int prime_count,
                                 struct target_slot *slot,
                                 uint8_t *probe_line,
                                 int reps)
{
    uint64_t total = 0;

    for (int i = 0; i < reps; i++) {
        uint64_t dt;
        flush_icache_all(ctx);
        prime_lines(prime_set, prime_count);
        if (slot)
            (void)try_exec_target(slot->target);
        dt = probe_one(&ctx->timer, probe_line);
        if (dt == UINT64_MAX)
            return dt;
        total += dt;
    }

    return total;
}

static uint64_t run_alias_arm_batch(const struct exp_ctx *ctx,
                                    alias_entry_fn_t victim_entry,
                                    enum alias_arm_id arm,
                                    uint8_t *const *prime_set,
                                    int prime_count,
                                    uint8_t *probe_line,
                                    int train_reps,
                                    int victim_rounds)
{
#ifdef __riscv
    uint64_t total = 0;
    alias_entry_fn_t train_entry = NULL;

    if (arm == ALIAS_ARM_NEGATIVE)
        train_entry = spec_train_neg_entry_pp_min;
    else if (arm == ALIAS_ARM_POSITIVE)
        train_entry = spec_train_pos_entry_pp_min;

    for (int r = 0; r < victim_rounds; r++) {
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
        dt = probe_one(&ctx->timer, probe_line);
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
    (void)probe_line;
    (void)train_reps;
    (void)victim_rounds;
    return 0;
#endif
}

static void warmup_alias(const struct exp_ctx *ctx,
                         alias_entry_fn_t victim_entry,
                         uint8_t *const *prime_set,
                         int prime_count,
                         uint8_t *probe_line,
                         int train_reps,
                         int victim_rounds)
{
    for (int i = 0; i < WARMUP_ROUNDS; i++) {
        const enum alias_arm_id *ord = g_alias_orders[i % 6];
        for (int j = 0; j < 3; j++) {
            (void)run_alias_arm_batch(ctx, victim_entry, ord[j],
                                      prime_set, prime_count,
                                      probe_line, train_reps, victim_rounds);
        }
    }
}

static void collect_alias(const struct exp_ctx *ctx,
                          alias_entry_fn_t victim_entry,
                          uint8_t *const *prime_set,
                          int prime_count,
                          uint8_t *probe_line,
                          int samples,
                          int train_reps,
                          int victim_rounds,
                          uint64_t *ctrl,
                          uint64_t *neg,
                          uint64_t *pos)
{
    for (int i = 0; i < samples; i++) {
        const enum alias_arm_id *ord = g_alias_orders[i % 6];
        for (int j = 0; j < 3; j++) {
            uint64_t *dst = NULL;

            if (ord[j] == ALIAS_ARM_CONTROL)
                dst = ctrl;
            else if (ord[j] == ALIAS_ARM_NEGATIVE)
                dst = neg;
            else
                dst = pos;

            dst[i] = run_alias_arm_batch(ctx, victim_entry, ord[j],
                                         prime_set, prime_count,
                                         probe_line, train_reps, victim_rounds);
        }
    }
}

static long double mean_u64(const uint64_t *arr, int n)
{
    long double sum = 0.0L;

    for (int i = 0; i < n; i++)
        sum += (long double)arr[i];
    return sum / (long double)n;
}

static void *xcalloc(size_t n, size_t sz)
{
    void *p = calloc(n, sz);
    if (!p) {
        perror("calloc");
        exit(1);
    }
    return p;
}

int main(int argc, char **argv)
{
    struct exp_ctx ctx;
    int samples = 64;
    int train_reps = 2048;
    int batch_reps = 256;
    enum timer_backend preferred_timer = TIMER_RDCYCLE;
    enum prep_mode prep_mode = PREP_AUTO;
    bool use_auto_timer = false;
    uint8_t *conf_pair[PRIME_LINE_COUNT];
    uint8_t *ctrl_pair[PRIME_LINE_COUNT];
    uint64_t *buf0;
    uint64_t *buf1;
    uint64_t *buf2;
    uint64_t *buf3;
    long double same_base, same_tx, same_nx, same_um, ctrl_base, ctrl_tx;
    long double same_ctrl, same_neg, same_pos, ctrl_ctrl, ctrl_neg, ctrl_pos;

    if (argc > 1)
        samples = atoi(argv[1]);
    if (argc > 2)
        train_reps = atoi(argv[2]);
    if (argc > 3)
        batch_reps = atoi(argv[3]);
    if (argc > 4 &&
        parse_timer_backend_arg(argv[4], &use_auto_timer, &preferred_timer) != 0) {
        fprintf(stderr, "invalid timer backend '%s' (expected auto|rdcycle|rdinstret|perf|rdtime|clock)\n",
                argv[4]);
        return 1;
    }
    if (argc > 5 && parse_prep_mode_arg(argv[5], &prep_mode) != 0) {
        fprintf(stderr, "invalid prep mode '%s' (expected auto|cacheops|fence_i|icache_iva)\n",
                argv[5]);
        return 1;
    }
    if (samples <= 0)
        samples = 64;
    if (train_reps <= 0)
        train_reps = 2048;
    if (batch_reps <= 0)
        batch_reps = 256;

    memset(&ctx, 0, sizeof(ctx));
    ctx.page_sz = (size_t)sysconf(_SC_PAGESIZE);
    ctx.cache_fd = open_cache_ops();
    ctx.prep_mode = prep_mode;

    if ((use_auto_timer ? timer_init(&ctx.timer)
                        : timer_init_preferred(&ctx.timer, preferred_timer)) != 0) {
        fprintf(stderr, "%s init failed\n",
                use_auto_timer ? "auto timer" : timer_backend_name(preferred_timer));
        return 1;
    }

    install_fault_handlers();

    if (setup_target_window(&ctx) != 0 || setup_probe_bundle(&ctx) != 0) {
        fprintf(stderr, "setup failed\n");
        return 1;
    }

    g_spec_train_target = (uintptr_t)ctx.slots[0].target;

    conf_pair[0] = ctx.pp.conf_lines[0];
    conf_pair[1] = ctx.pp.conf_lines[1];
    ctrl_pair[0] = ctx.pp.ctrl_lines[0];
    ctrl_pair[1] = ctx.pp.ctrl_lines[1];

    buf0 = xcalloc((size_t)samples, sizeof(*buf0));
    buf1 = xcalloc((size_t)samples, sizeof(*buf1));
    buf2 = xcalloc((size_t)samples, sizeof(*buf2));
    buf3 = xcalloc((size_t)samples, sizeof(*buf3));

    for (int i = 0; i < samples; i++) {
        buf0[i] = run_direct_batch(&ctx, conf_pair, PRIME_LINE_COUNT, NULL,
                                   ctx.pp.conf_lines[0], batch_reps);
        buf1[i] = run_direct_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                   ctx.pp.conf_lines[0], batch_reps);
        buf2[i] = run_direct_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                   ctx.pp.conf_lines[0], batch_reps);
        buf3[i] = run_direct_batch(&ctx, conf_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                   ctx.pp.conf_lines[0], batch_reps);
    }
    same_base = mean_u64(buf0, samples);
    same_tx = mean_u64(buf1, samples);
    same_nx = mean_u64(buf2, samples);
    same_um = mean_u64(buf3, samples);

    for (int i = 0; i < samples; i++) {
        buf0[i] = run_direct_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, NULL,
                                   ctx.pp.ctrl_lines[0], batch_reps);
        buf1[i] = run_direct_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[0],
                                   ctx.pp.ctrl_lines[0], batch_reps);
    }
    ctrl_base = mean_u64(buf0, samples);
    ctrl_tx = mean_u64(buf1, samples);

    warmup_alias(&ctx, spec_victim_ret_source_pp_min,
                 conf_pair, PRIME_LINE_COUNT,
                 ctx.pp.conf_lines[0], train_reps, batch_reps);
    collect_alias(&ctx, spec_victim_ret_source_pp_min,
                  conf_pair, PRIME_LINE_COUNT,
                  ctx.pp.conf_lines[0], samples, train_reps, batch_reps,
                  buf0, buf1, buf2);
    same_ctrl = mean_u64(buf0, samples);
    same_neg = mean_u64(buf1, samples);
    same_pos = mean_u64(buf2, samples);

    warmup_alias(&ctx, spec_victim_ret_source_pp_min,
                 ctrl_pair, PRIME_LINE_COUNT,
                 ctx.pp.ctrl_lines[0], train_reps, batch_reps);
    collect_alias(&ctx, spec_victim_ret_source_pp_min,
                  ctrl_pair, PRIME_LINE_COUNT,
                  ctx.pp.ctrl_lines[0], samples, train_reps, batch_reps,
                  buf0, buf1, buf2);
    ctrl_ctrl = mean_u64(buf0, samples);
    ctrl_neg = mean_u64(buf1, samples);
    ctrl_pos = mean_u64(buf2, samples);

    printf("single-line FIFO probe (probe conf[0]/ctrl[0], prime order conf[0]->conf[1])\n");
    printf("requested_timer=%s selected_timer=%s prep_mode=%s cache_ops=%s samples=%d train_reps=%d batch_reps=%d\n",
           use_auto_timer ? "auto" : timer_backend_name(preferred_timer),
           ctx.timer.name,
           prep_mode_name(ctx.prep_mode),
           (ctx.cache_fd >= 0) ? "on" : "off",
           samples, train_reps, batch_reps);
    printf("target_set=%u ctrl_set=%u\n", ctx.pp.target_idx, ctx.pp.ctrl_idx);
    printf("[direct-oldline-abs-batch] same_base=%.3Lf same_tx=%.3Lf same_nx=%.3Lf same_um=%.3Lf ctrl_base=%.3Lf ctrl_tx=%.3Lf\n",
           same_base, same_tx, same_nx, same_um, ctrl_base, ctrl_tx);
    printf("[direct-oldline-abs-per-probe] same_base=%.3Lf same_tx=%.3Lf same_nx=%.3Lf same_um=%.3Lf ctrl_base=%.3Lf ctrl_tx=%.3Lf\n",
           same_base / (long double)batch_reps,
           same_tx / (long double)batch_reps,
           same_nx / (long double)batch_reps,
           same_um / (long double)batch_reps,
           ctrl_base / (long double)batch_reps,
           ctrl_tx / (long double)batch_reps);
    printf("[direct-oldline] tx-base=%.3Lf nx-base=%.3Lf um-base=%.3Lf ctrl_tx-base=%.3Lf\n",
           same_tx - same_base,
           same_nx - same_base,
           same_um - same_base,
           ctrl_tx - ctrl_base);
    printf("[spec-ret-oldline] same(pos-ctrl)=%.3Lf same(pos-neg)=%.3Lf ctrl(pos-ctrl)=%.3Lf ctrl(pos-neg)=%.3Lf\n",
           same_pos - same_ctrl,
           same_pos - same_neg,
           ctrl_pos - ctrl_ctrl,
           ctrl_pos - ctrl_neg);

    free(buf0);
    free(buf1);
    free(buf2);
    free(buf3);
    if (ctx.pp.region)
        munmap(ctx.pp.region, ctx.pp.region_len);
    if (ctx.target_window)
        munmap(ctx.target_window, ctx.target_window_len);
    if (ctx.cache_fd >= 0)
        close(ctx.cache_fd);
    timer_close(&ctx.timer);
    return 0;
}
