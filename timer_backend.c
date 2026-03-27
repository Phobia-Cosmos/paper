#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "timer_backend.h"

#include <linux/perf_event.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#ifndef PERF_ATTR_SIZE_VER0
#define PERF_ATTR_SIZE_VER0 64
#endif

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
static uint64_t read_rdcycle(void)
{
    return 0;
}

static uint64_t read_rdinstret(void)
{
    return 0;
}

static uint64_t read_rdtime(void)
{
    return 0;
}
#endif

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

static uint64_t read_decimal_file_u64(const char *path)
{
    FILE *fp;
    unsigned long long value = 0;

    if (!path)
        return 0;

    fp = fopen(path, "r");
    if (!fp)
        return 0;

    if (fscanf(fp, "%llu", &value) != 1)
        value = 0;

    fclose(fp);
    return (uint64_t)value;
}

// TODO:这个函数的作用是什么？
static uint64_t read_be32_file_u64(const char *path)
{
    FILE *fp;
    unsigned char buf[4];

    if (!path)
        return 0;

    fp = fopen(path, "rb");
    if (!fp)
        return 0;

    if (fread(buf, 1, sizeof(buf), fp) != sizeof(buf)) {
        fclose(fp);
        return 0;
    }

    fclose(fp);
    return ((uint64_t)buf[0] << 24) |
           ((uint64_t)buf[1] << 16) |
           ((uint64_t)buf[2] << 8) |
           (uint64_t)buf[3];
}

static uint64_t read_cpu_cycle_hz(void)
{
    static const char *const paths[] = {
        "/sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq",
        "/sys/devices/system/cpu/cpufreq/policy0/cpuinfo_cur_freq",
        "/sys/devices/system/cpu/cpufreq/policy0/cpuinfo_max_freq",
    };

    // TODO：为什么按照这个顺序进行读取呢？
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        const uint64_t khz = read_decimal_file_u64(paths[i]);
        if (khz != 0)
            return khz * 1000ull;
    }

    return 0;
}

static uint64_t read_riscv_timebase_hz(void)
{
    const uint64_t hz = read_be32_file_u64("/proc/device-tree/cpus/timebase-frequency");
    return hz ? hz : 3000000ull;
}

static void timer_ctx_reset(struct timer_ctx *ctx, enum timer_backend backend)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->backend = backend;
    ctx->perf_fd = -1;
    ctx->name = timer_backend_name(backend);
}

static int perf_event_open_hardware(uint64_t config)
{
    struct perf_event_attr attr;

    memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = PERF_TYPE_HARDWARE;
    attr.config = config;
    attr.disabled = 1;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;
    attr.exclude_idle = 1;

    return (int)syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0);
}

static int perf_fd_reset_enable(int fd)
{
    if (fd < 0)
        return -1;
    if (ioctl(fd, PERF_EVENT_IOC_RESET, 0) != 0)
        return -1;
    if (ioctl(fd, PERF_EVENT_IOC_ENABLE, 0) != 0)
        return -1;
    return 0;
}

static int direct_counter_progress_ok(uint64_t (*reader)(void))
{
    uint64_t v0;
    uint64_t v1;
    volatile uint64_t sink = 0;

    if (!reader)
        return 0;

    v0 = reader();
    for (int i = 0; i < 100000; i++)
        sink += (uint64_t)i ^ ((uint64_t)i << 1);
    v1 = reader();
    (void)sink;
    return v1 > v0;
}

static int direct_counter_probe(uint64_t *v0, uint64_t *v1, uint64_t (*reader)(void))
{
    volatile uint64_t sink = 0;

    if (!v0 || !v1 || !reader)
        return -1;

    *v0 = reader();
    for (int i = 0; i < 100000; i++)
        sink += (uint64_t)i;
    *v1 = reader();
    (void)sink;
    return (*v1 > *v0) ? 0 : -1;
}

static int perf_cycles_selftest(int fd, uint64_t *delta_out)
{
    uint64_t v0 = 0;
    uint64_t v1 = 0;
    volatile uint64_t sink = 0;

    if (fd < 0)
        return -1;
    if (perf_fd_reset_enable(fd) != 0)
        return -1;
    if (read(fd, &v0, sizeof(v0)) != (ssize_t)sizeof(v0))
        return -1;

    for (int i = 0; i < 100000; i++)
        sink += (uint64_t)i ^ ((uint64_t)i << 1);

    if (read(fd, &v1, sizeof(v1)) != (ssize_t)sizeof(v1))
        return -1;

    (void)sink;
    if (v1 <= v0)
        return -1;
    if (delta_out)
        *delta_out = v1 - v0;
    return 0;
}

static int perf_enable_direct_counter(struct timer_ctx *ctx,
                                      enum timer_backend backend,
                                      uint64_t perf_config,
                                      uint64_t ticks_per_sec,
                                      uint64_t (*reader)(void))
{
    const long pg = sysconf(_SC_PAGESIZE);
    int fd;
    void *map;

    if (!ctx)
        return -1;

    timer_ctx_reset(ctx, backend);

    fd = perf_event_open_hardware(perf_config);
    if (fd < 0)
        return -1;
    if (pg <= 0) {
        close(fd);
        return -1;
    }

    map = mmap(NULL, (size_t)pg, PROT_READ, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) {
        close(fd);
        return -1;
    }

    if (perf_fd_reset_enable(fd) != 0) {
        munmap(map, (size_t)pg);
        close(fd);
        return -1;
    }

    ctx->perf_fd = fd;
    ctx->perf_mmap_page = map;
    ctx->perf_mmap_len = (size_t)pg;
    ctx->ticks_per_sec = ticks_per_sec;

    if (!direct_counter_progress_ok(reader)) {
        timer_close(ctx);
        return -1;
    }

    return 0;
}

int timer_backend_enable_rdcycle_via_perf_mmap(struct timer_ctx *ctx)
{
    return perf_enable_direct_counter(ctx,
                                      TIMER_RDCYCLE,
                                      PERF_COUNT_HW_CPU_CYCLES,
                                      read_cpu_cycle_hz(),
                                      read_rdcycle);
}

int timer_backend_enable_rdinstret_via_perf_mmap(struct timer_ctx *ctx)
{
    return perf_enable_direct_counter(ctx,
                                      TIMER_RDINSTRET,
                                      PERF_COUNT_HW_INSTRUCTIONS,
                                      0,
                                      read_rdinstret);
}

int timer_backend_probe_rdcycle(uint64_t *v0, uint64_t *v1)
{
    struct timer_ctx ctx;
    int rc;

    if (timer_backend_enable_rdcycle_via_perf_mmap(&ctx) != 0)
        return -1;

    rc = direct_counter_probe(v0, v1, read_rdcycle);
    timer_close(&ctx);
    return rc;
}

int timer_backend_probe_rdinstret(uint64_t *v0, uint64_t *v1)
{
    struct timer_ctx ctx;
    int rc;

    if (timer_backend_enable_rdinstret_via_perf_mmap(&ctx) != 0)
        return -1;

    rc = direct_counter_probe(v0, v1, read_rdinstret);
    timer_close(&ctx);
    return rc;
}

int timer_backend_probe_rdtime(uint64_t *v0, uint64_t *v1)
{
    return direct_counter_probe(v0, v1, read_rdtime);
}

const char *timer_backend_name(enum timer_backend backend)
{
    switch (backend) {
    case TIMER_RDCYCLE:
        return "rdcycle";
    case TIMER_RDINSTRET:
        return "rdinstret";
    case TIMER_PERF_CYCLES:
        return "perf_event_cpu_cycles";
    case TIMER_RDTIME:
        return "rdtime";
    case TIMER_CLOCK_MONO_RAW:
    default:
        return "clock_monotonic_raw";
    }
}

static int timer_init_one(struct timer_ctx *ctx, enum timer_backend backend)
{
    int fd;
    uint64_t delta = 0;

    if (!ctx)
        return -1;

    switch (backend) {
    case TIMER_RDCYCLE:
        return timer_backend_enable_rdcycle_via_perf_mmap(ctx);
    case TIMER_RDINSTRET:
        return timer_backend_enable_rdinstret_via_perf_mmap(ctx);
    case TIMER_PERF_CYCLES:
        timer_ctx_reset(ctx, backend);
        fd = perf_event_open_hardware(PERF_COUNT_HW_CPU_CYCLES);
        if (fd < 0)
            return -1;
        if (perf_cycles_selftest(fd, &delta) != 0) {
            close(fd);
            return -1;
        }
        ctx->perf_fd = fd;
        ctx->ticks_per_sec = read_cpu_cycle_hz();
        return 0;
    case TIMER_RDTIME:
        timer_ctx_reset(ctx, backend);
        if (!direct_counter_progress_ok(read_rdtime))
            return -1;
        ctx->ticks_per_sec = read_riscv_timebase_hz();
        return 0;
    case TIMER_CLOCK_MONO_RAW:
        timer_ctx_reset(ctx, backend);
        ctx->ticks_per_sec = 1000000000ull;
        return 0;
    default:
        return -1;
    }
}

int timer_init_preferred(struct timer_ctx *ctx, enum timer_backend preferred)
{
    return timer_init_one(ctx, preferred);
}

// TODO：为什么这里还是会有rdcycle和perf cycle？
int timer_init(struct timer_ctx *ctx)
{
    static const enum timer_backend order[] = {
        TIMER_RDCYCLE,
        TIMER_PERF_CYCLES,
        TIMER_RDTIME,
        TIMER_CLOCK_MONO_RAW,
    };

    if (!ctx)
        return -1;

    for (size_t i = 0; i < sizeof(order) / sizeof(order[0]); i++) {
        if (timer_init_preferred(ctx, order[i]) == 0)
            return 0;
    }

    return -1;
}

void timer_close(struct timer_ctx *ctx)
{
    if (!ctx)
        return;

    if (ctx->perf_fd >= 0) {
        (void)ioctl(ctx->perf_fd, PERF_EVENT_IOC_DISABLE, 0);
        close(ctx->perf_fd);
    }

    if (ctx->perf_mmap_page && ctx->perf_mmap_page != MAP_FAILED)
        munmap(ctx->perf_mmap_page, ctx->perf_mmap_len);

    ctx->perf_fd = -1;
    ctx->perf_mmap_page = NULL;
    ctx->perf_mmap_len = 0;
}

uint64_t timer_read(const struct timer_ctx *ctx)
{
    uint64_t v = 0;

    if (!ctx)
        return 0;

    switch (ctx->backend) {
    case TIMER_RDCYCLE:
        return read_rdcycle();
    case TIMER_RDINSTRET:
        return read_rdinstret();
    case TIMER_PERF_CYCLES:
        if (ctx->perf_fd < 0)
            return 0;
        if (read(ctx->perf_fd, &v, sizeof(v)) != (ssize_t)sizeof(v))
            return 0;
        return v;
    case TIMER_RDTIME:
        return read_rdtime();
    case TIMER_CLOCK_MONO_RAW:
    default:
        return read_clock_mono_raw();
    }
}
