#ifndef PAPER_TIMER_BACKEND_H
#define PAPER_TIMER_BACKEND_H

#include <stddef.h>
#include <stdint.h>

enum timer_backend {
    TIMER_RDCYCLE = 0,
    TIMER_RDINSTRET,
    TIMER_PERF_CYCLES,
    TIMER_RDTIME,
    TIMER_CLOCK_MONO_RAW,
};

struct timer_ctx {
    enum timer_backend backend;
    int perf_fd;
    void *perf_mmap_page;
    size_t perf_mmap_len;
    uint64_t ticks_per_sec;
    const char *name;
};

int timer_init(struct timer_ctx *ctx);
int timer_init_preferred(struct timer_ctx *ctx, enum timer_backend preferred);
void timer_close(struct timer_ctx *ctx);
uint64_t timer_read(const struct timer_ctx *ctx);
const char *timer_backend_name(enum timer_backend backend);

int timer_backend_probe_rdcycle(uint64_t *v0, uint64_t *v1);
int timer_backend_probe_rdinstret(uint64_t *v0, uint64_t *v1);
int timer_backend_probe_rdtime(uint64_t *v0, uint64_t *v1);
int timer_backend_enable_rdcycle_via_perf_mmap(struct timer_ctx *ctx);
int timer_backend_enable_rdinstret_via_perf_mmap(struct timer_ctx *ctx);

static inline int timer_has_scale(const struct timer_ctx *ctx)
{
    return ctx && ctx->ticks_per_sec != 0;
}

static inline double timer_ticks_to_ns(const struct timer_ctx *ctx, uint64_t ticks)
{
    if (!timer_has_scale(ctx))
        return 0.0;
    return (double)ticks * 1000000000.0 / (double)ctx->ticks_per_sec;
}

static inline double timer_ticks_to_us(const struct timer_ctx *ctx, uint64_t ticks)
{
    if (!timer_has_scale(ctx))
        return 0.0;
    return (double)ticks * 1000000.0 / (double)ctx->ticks_per_sec;
}

#endif
