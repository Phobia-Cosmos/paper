#ifndef C910_SECURITY_LAB_TIMER_BACKEND_H
#define C910_SECURITY_LAB_TIMER_BACKEND_H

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

#endif
