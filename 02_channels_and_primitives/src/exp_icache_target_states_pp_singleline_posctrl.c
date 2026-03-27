#define _GNU_SOURCE

#include "cache_ops_abi.h"
#include "timer_backend.h"

#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define ICACHE_LINE_BYTES 64u
#define ICACHE_SETS 512u
#define ICACHE_SET_SPAN (ICACHE_LINE_BYTES * ICACHE_SETS)
#define TARGET_SLOT_COUNT 3
#define PRIME_LINE_COUNT 2
#define WARMUP_ROUNDS 6

enum target_state {
    TARGET_UNMAPPED = 0,
    TARGET_MAPPED_NX,
    TARGET_MAPPED_X,
};

enum spec_arm_id {
    SPEC_ARM_CONTROL = 0,
    SPEC_ARM_POSITIVE,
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
    struct timer_ctx timer;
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

static int open_cache_ops(void)
{
    const int fd = open("/dev/cache_ops", O_RDWR);
    return (fd >= 0) ? fd : -1;
}

static void flush_icache_all(const struct exp_ctx *ctx)
{
    if (ctx->cache_fd >= 0)
        (void)ioctl(ctx->cache_fd, CACHE_OP_ICACHE_IALL, 0);
#ifdef __riscv
    asm volatile("fence.i" ::: "memory");
#endif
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

typedef uint64_t (*spec_entry_fn_t)(uint64_t);

static int exec_line(void *addr)
{
    void (*fn)(void) = (void (*)(void))addr;
    fn();
    return 0;
}

#define SPEC_JALR_PREP_NOP_INSNS 13
#define SPEC_LINE_END_NOP_INSNS 15
#define SPEC_STR1(x) #x
#define SPEC_STR(x) SPEC_STR1(x)

__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".p2align 12\n"
".global spec_train_pos_entry_pp_posctrl\n"
"spec_train_pos_entry_pp_posctrl:\n"
"1: auipc t1, %pcrel_hi(g_spec_train_target)\n"
"ld t0, %pcrel_lo(1b)(t1)\n"
".rept " SPEC_STR(SPEC_JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_train_pos_source_pp_posctrl\n"
"spec_train_pos_source_pp_posctrl:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " SPEC_STR(SPEC_LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global spec_victim_ret_source_pp_posctrl\n"
"spec_victim_ret_source_pp_posctrl:\n"
"jalr x0, x1, 0\n"
".option pop\n"
);

extern uint64_t spec_train_pos_entry_pp_posctrl(uint64_t x);
extern uint64_t spec_victim_ret_source_pp_posctrl(uint64_t x);

#else

typedef uint64_t (*spec_entry_fn_t)(uint64_t);

static int exec_line(void *addr) { (void)addr; return -ENOSYS; }
static __attribute__((unused)) uint64_t spec_train_pos_entry_pp_posctrl(uint64_t x) { return x; }
static uint64_t spec_victim_ret_source_pp_posctrl(uint64_t x) { return x; }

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
    const uint64_t t0 = timer_read(timer);
    if (exec_line(line) != 0)
        return UINT64_MAX;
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

static uint64_t run_spec_arm_batch(const struct exp_ctx *ctx,
                                   spec_entry_fn_t victim_entry,
                                   enum spec_arm_id arm,
                                   uint8_t *const *prime_set,
                                   int prime_count,
                                   uint8_t *probe_line,
                                   int train_reps,
                                   int victim_rounds)
{
#ifdef __riscv
    uint64_t total = 0;

    for (int r = 0; r < victim_rounds; r++) {
        uint64_t x = 1;
        uint64_t dt;

        if (arm == SPEC_ARM_POSITIVE) {
            for (int i = 0; i < train_reps; i++)
                x = spec_train_pos_entry_pp_posctrl(x);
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

static void warmup_spec(const struct exp_ctx *ctx,
                        spec_entry_fn_t victim_entry,
                        uint8_t *const *prime_set,
                        int prime_count,
                        uint8_t *probe_line,
                        int train_reps,
                        int victim_rounds)
{
    for (int i = 0; i < WARMUP_ROUNDS; i++) {
        const enum spec_arm_id first = (i & 1) ? SPEC_ARM_POSITIVE : SPEC_ARM_CONTROL;
        const enum spec_arm_id second = (first == SPEC_ARM_CONTROL) ? SPEC_ARM_POSITIVE : SPEC_ARM_CONTROL;
        (void)run_spec_arm_batch(ctx, victim_entry, first,
                                 prime_set, prime_count,
                                 probe_line, train_reps, victim_rounds);
        (void)run_spec_arm_batch(ctx, victim_entry, second,
                                 prime_set, prime_count,
                                 probe_line, train_reps, victim_rounds);
    }
}

static void collect_spec(const struct exp_ctx *ctx,
                         spec_entry_fn_t victim_entry,
                         uint8_t *const *prime_set,
                         int prime_count,
                         uint8_t *probe_line,
                         int samples,
                         int train_reps,
                         int victim_rounds,
                         uint64_t *control,
                         uint64_t *positive)
{
    for (int i = 0; i < samples; i++) {
        if ((i & 1) == 0) {
            control[i] = run_spec_arm_batch(ctx, victim_entry, SPEC_ARM_CONTROL,
                                            prime_set, prime_count,
                                            probe_line, train_reps, victim_rounds);
            positive[i] = run_spec_arm_batch(ctx, victim_entry, SPEC_ARM_POSITIVE,
                                             prime_set, prime_count,
                                             probe_line, train_reps, victim_rounds);
        } else {
            positive[i] = run_spec_arm_batch(ctx, victim_entry, SPEC_ARM_POSITIVE,
                                             prime_set, prime_count,
                                             probe_line, train_reps, victim_rounds);
            control[i] = run_spec_arm_batch(ctx, victim_entry, SPEC_ARM_CONTROL,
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
    int samples = 128;
    int train_reps = 2048;
    int batch_reps = 256;
    uint8_t *conf_pair[PRIME_LINE_COUNT];
    uint8_t *ctrl_pair[PRIME_LINE_COUNT];
    uint64_t *buf0;
    uint64_t *buf1;
    uint64_t *buf2;
    uint64_t *buf3;
    long double same_base, same_tx, same_nx, same_um, ctrl_base, ctrl_tx, ctrl_nx, ctrl_um;
    long double same_ctrl, same_pos, ctrl_ctrl, ctrl_pos;

    if (argc > 1)
        samples = atoi(argv[1]);
    if (argc > 2)
        train_reps = atoi(argv[2]);
    if (argc > 3)
        batch_reps = atoi(argv[3]);
    if (samples <= 0)
        samples = 128;
    if (train_reps <= 0)
        train_reps = 2048;
    if (batch_reps <= 0)
        batch_reps = 256;

    memset(&ctx, 0, sizeof(ctx));
    ctx.page_sz = (size_t)sysconf(_SC_PAGESIZE);
    ctx.cache_fd = open_cache_ops();

    if (timer_init_preferred(&ctx.timer, TIMER_RDCYCLE) != 0) {
        fprintf(stderr, "rdcycle init failed\n");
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
        buf2[i] = run_direct_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[1],
                                   ctx.pp.ctrl_lines[0], batch_reps);
        buf3[i] = run_direct_batch(&ctx, ctrl_pair, PRIME_LINE_COUNT, &ctx.slots[2],
                                   ctx.pp.ctrl_lines[0], batch_reps);
    }
    ctrl_base = mean_u64(buf0, samples);
    ctrl_tx = mean_u64(buf1, samples);
    ctrl_nx = mean_u64(buf2, samples);
    ctrl_um = mean_u64(buf3, samples);

    warmup_spec(&ctx, spec_victim_ret_source_pp_posctrl,
                conf_pair, PRIME_LINE_COUNT,
                ctx.pp.conf_lines[0], train_reps, batch_reps);
    collect_spec(&ctx, spec_victim_ret_source_pp_posctrl,
                 conf_pair, PRIME_LINE_COUNT,
                 ctx.pp.conf_lines[0], samples, train_reps, batch_reps,
                 buf0, buf1);
    same_ctrl = mean_u64(buf0, samples);
    same_pos = mean_u64(buf1, samples);

    warmup_spec(&ctx, spec_victim_ret_source_pp_posctrl,
                ctrl_pair, PRIME_LINE_COUNT,
                ctx.pp.ctrl_lines[0], train_reps, batch_reps);
    collect_spec(&ctx, spec_victim_ret_source_pp_posctrl,
                 ctrl_pair, PRIME_LINE_COUNT,
                 ctx.pp.ctrl_lines[0], samples, train_reps, batch_reps,
                 buf2, buf3);
    ctrl_ctrl = mean_u64(buf2, samples);
    ctrl_pos = mean_u64(buf3, samples);

    printf("single-line pos-vs-control only (probe old line conf[0]/ctrl[0])\n");
    printf("timer=%s cache_ops=%s samples=%d train_reps=%d batch_reps=%d\n",
           ctx.timer.name,
           (ctx.cache_fd >= 0) ? "on" : "off",
           samples, train_reps, batch_reps);
    printf("target_set=%u ctrl_set=%u\n", ctx.pp.target_idx, ctx.pp.ctrl_idx);
    printf("[direct-oldline-same] tx-base=%.3Lf nx-base=%.3Lf um-base=%.3Lf\n",
           same_tx - same_base,
           same_nx - same_base,
           same_um - same_base);
    printf("[direct-oldline-ctrl] tx-base=%.3Lf nx-base=%.3Lf um-base=%.3Lf\n",
           ctrl_tx - ctrl_base,
           ctrl_nx - ctrl_base,
           ctrl_um - ctrl_base);
    printf("[spec-ret-oldline] same(pos-ctrl)=%.3Lf ctrl(pos-ctrl)=%.3Lf signal=%.3Lf\n",
           same_pos - same_ctrl,
           ctrl_pos - ctrl_ctrl,
           (same_pos - same_ctrl) - (ctrl_pos - ctrl_ctrl));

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
