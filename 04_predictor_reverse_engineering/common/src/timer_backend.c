#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "timer_backend.h"

#include <linux/perf_event.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#ifndef PERF_ATTR_SIZE_VER0
#define PERF_ATTR_SIZE_VER0 64
#endif

static sigjmp_buf g_sigill_jmp;
static volatile sig_atomic_t g_sigill_active;

static void sigill_handler(int sig)
{
    (void)sig;
    if (g_sigill_active)
        siglongjmp(g_sigill_jmp, 1);
}

static int install_sigill_handler(struct sigaction *old)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigill_handler;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGILL, &sa, old) != 0)
        return -1;
    return 0;
}

static void restore_sigill_handler(const struct sigaction *old)
{
    (void)sigaction(SIGILL, old, NULL);
}

static int safe_probe_u64(uint64_t *out, uint64_t (*reader)(void))
{
    struct sigaction old;

    if (!out || !reader)
        return -1;

    if (install_sigill_handler(&old) != 0)
        return -1;

    g_sigill_active = 1;
    if (sigsetjmp(g_sigill_jmp, 1) != 0) {
        g_sigill_active = 0;
        restore_sigill_handler(&old);
        return -1;
    }

    *out = reader();
    g_sigill_active = 0;
    restore_sigill_handler(&old);
    return 0;
}

static uint64_t read_clock_mono_raw(void)
{
    struct timespec ts;
#ifdef CLOCK_MONOTONIC_RAW
    const clockid_t clk = CLOCK_MONOTONIC_RAW;
#else
    const clockid_t clk = CLOCK_MONOTONIC;
#endif
    if (clock_gettime(clk, &ts) != 0)
        return 0;
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

#ifdef __riscv
static uint64_t read_rdcycle(void)
{
    uint64_t v;
    asm volatile("rdcycle %0" : "=r"(v));
    return v;
}

static uint64_t read_rdinstret(void)
{
    uint64_t v;
    asm volatile("rdinstret %0" : "=r"(v));
    return v;
}

static uint64_t read_rdtime(void)
{
    uint64_t v;
    asm volatile("rdtime %0" : "=r"(v));
    return v;
}
#else
static __attribute__((unused)) uint64_t read_rdcycle(void)
{
    return 0;
}

static __attribute__((unused)) uint64_t read_rdinstret(void)
{
    return 0;
}

static __attribute__((unused)) uint64_t read_rdtime(void)
{
    return 0;
}
#endif

static long perf_event_open_cycles(void)
{
    struct perf_event_attr attr;

    memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = PERF_TYPE_HARDWARE;
    attr.config = PERF_COUNT_HW_CPU_CYCLES;
    attr.disabled = 0;
    attr.exclude_kernel = 0;
    attr.exclude_hv = 1;
    attr.exclude_idle = 0;

    return syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0);
}

static int perf_cycles_read_delta(int fd, uint64_t *delta)
{
    uint64_t v0 = 0;
    uint64_t v1 = 0;
    volatile uint64_t sink = 0;

    if (read(fd, &v0, sizeof(v0)) != (ssize_t)sizeof(v0))
        return -1;

    for (int i = 0; i < 100000; i++)
        sink += (uint64_t)i;

    if (read(fd, &v1, sizeof(v1)) != (ssize_t)sizeof(v1))
        return -1;

    (void)sink;
    *delta = v1 - v0;
    return 0;
}

int timer_backend_probe_rdcycle(uint64_t *v0, uint64_t *v1)
{
#ifndef __riscv
    (void)v0;
    (void)v1;
    return -1;
#else
    if (safe_probe_u64(v0, read_rdcycle) != 0)
        return -1;
    if (safe_probe_u64(v1, read_rdcycle) != 0)
        return -1;
    return 0;
#endif
}

int timer_backend_probe_rdinstret(uint64_t *v0, uint64_t *v1)
{
#ifndef __riscv
    (void)v0;
    (void)v1;
    return -1;
#else
    if (safe_probe_u64(v0, read_rdinstret) != 0)
        return -1;
    if (safe_probe_u64(v1, read_rdinstret) != 0)
        return -1;
    return 0;
#endif
}

int timer_backend_probe_rdtime(uint64_t *v0, uint64_t *v1)
{
#ifndef __riscv
    (void)v0;
    (void)v1;
    return -1;
#else
    if (safe_probe_u64(v0, read_rdtime) != 0)
        return -1;
    if (safe_probe_u64(v1, read_rdtime) != 0)
        return -1;
    return 0;
#endif
}

static int probe_rdcycle_ok(void)
{
    uint64_t v0 = 0;
    uint64_t v1 = 0;
    volatile uint64_t sink = 0;

    if (timer_backend_probe_rdcycle(&v0, &v1) != 0)
        return 0;

    for (int i = 0; i < 100000; i++)
        sink += (uint64_t)i;

    if (safe_probe_u64(&v1, read_rdcycle) != 0)
        return 0;

    (void)sink;
    return (v1 > v0);
}

static int probe_rdtime_ok(void)
{
    uint64_t v0 = 0;
    uint64_t v1 = 0;
    volatile uint64_t sink = 0;

    if (timer_backend_probe_rdtime(&v0, &v1) != 0)
        return 0;

    for (int i = 0; i < 100000; i++)
        sink += (uint64_t)i;

    if (safe_probe_u64(&v1, read_rdtime) != 0)
        return 0;

    (void)sink;
    return (v1 > v0);
}

int timer_init(struct timer_ctx *ctx)
{
    long fd;
    uint64_t delta = 0;

    if (!ctx)
        return -1;

    memset(ctx, 0, sizeof(*ctx));
    ctx->perf_fd = -1;

    if (probe_rdcycle_ok()) {
        ctx->backend = TIMER_RDCYCLE;
        ctx->ticks_per_sec = 0;
        ctx->name = "rdcycle";
        return 0;
    }

    fd = perf_event_open_cycles();
    if (fd >= 0) {
        if (ioctl((int)fd, PERF_EVENT_IOC_RESET, 0) == 0 &&
            perf_cycles_read_delta((int)fd, &delta) == 0 &&
            delta > 0) {
            ctx->backend = TIMER_PERF_CYCLES;
            ctx->perf_fd = (int)fd;
            ctx->ticks_per_sec = 0;
            ctx->name = "perf_event_cpu_cycles";
            return 0;
        }
        close((int)fd);
    }

    if (probe_rdtime_ok()) {
        ctx->backend = TIMER_RDTIME;
        ctx->ticks_per_sec = 3000000ull;
        ctx->name = "rdtime";
        return 0;
    }

    ctx->backend = TIMER_CLOCK_MONO_RAW;
    ctx->ticks_per_sec = 1000000000ull;
    ctx->name = "clock_monotonic_raw";
    return 0;
}

void timer_close(struct timer_ctx *ctx)
{
    if (!ctx)
        return;

    if (ctx->perf_fd >= 0)
        close(ctx->perf_fd);

    ctx->perf_fd = -1;
}

uint64_t timer_read(const struct timer_ctx *ctx)
{
    uint64_t v;

    if (!ctx)
        return 0;

    switch (ctx->backend) {
    case TIMER_RDCYCLE:
        if (safe_probe_u64(&v, read_rdcycle) != 0)
            return 0;
        return v;
    case TIMER_PERF_CYCLES:
        v = 0;
        if (ctx->perf_fd < 0)
            return 0;
        if (read(ctx->perf_fd, &v, sizeof(v)) != (ssize_t)sizeof(v))
            return 0;
        return v;
    case TIMER_RDTIME:
        if (safe_probe_u64(&v, read_rdtime) != 0)
            return 0;
        return v;
    case TIMER_CLOCK_MONO_RAW:
    default:
        return read_clock_mono_raw();
    }
}
