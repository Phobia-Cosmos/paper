#define _GNU_SOURCE

#include "cache_ops_abi.h"
#include "nb_stage_common.h"

#include <fcntl.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifdef __riscv

/*
 * Purpose:
 *   Convert the victim enum into the short names used in logs and tables.
 *
 * How it works:
 *   This is a direct switch over the four victim families currently supported
 *   by the stage-split experiments.
 */
const char *nb_victim_kind_name(enum nb_victim_kind kind)
{
    switch (kind) {
    case NB_VICTIM_DIRECT:
        return "direct";
    case NB_VICTIM_INDIRECT:
        return "indirect";
    case NB_VICTIM_CONDITIONAL:
        return "conditional";
    case NB_VICTIM_RET:
        return "ret";
    case NB_VICTIM_COUNT:
    default:
        return "unknown";
    }
}

/*
 * Purpose:
 *   Parse a human-readable timer name from the command line.
 *
 * How it works:
 *   The existing timer backend already supports rdcycle / perf / rdtime / clock.
 *   This helper only maps strings to that enum.
 */
enum timer_backend nb_parse_timer_choice(const char *name, int *ok)
{
    if (ok)
        *ok = 1;

    if (!name || strcmp(name, "auto") == 0)
        return (enum timer_backend)-1;
    if (strcmp(name, "rdcycle") == 0)
        return TIMER_RDCYCLE;
    if (strcmp(name, "perf") == 0 || strcmp(name, "perf_event_cpu_cycles") == 0)
        return TIMER_PERF_CYCLES;
    if (strcmp(name, "rdtime") == 0)
        return TIMER_RDTIME;
    if (strcmp(name, "clock") == 0 || strcmp(name, "clock_monotonic_raw") == 0)
        return TIMER_CLOCK_MONO_RAW;

    if (ok)
        *ok = 0;
    return (enum timer_backend)-1;
}

/*
 * Purpose:
 *   Initialize the requested timer backend, or use automatic probing.
 */
int nb_timer_init_choice(struct timer_ctx *timer, enum timer_backend choice)
{
    if ((int)choice < 0)
        return timer_init(timer);
    return timer_init_preferred(timer, choice);
}

/*
 * Purpose:
 *   Reduce scheduler noise before timing or counting very small effects.
 *
 * How it works:
 *   - pin to CPU0
 *   - request FIFO scheduling
 *   - lower nice value
 *   All steps are best-effort.
 */
void nb_pin_cpu0_realtime(void)
{
    cpu_set_t set;
    struct sched_param sp;

    CPU_ZERO(&set);
    CPU_SET(0, &set);
    (void)sched_setaffinity(0, sizeof(set), &set);

    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 80;
    (void)sched_setscheduler(0, SCHED_FIFO, &sp);
    (void)setpriority(PRIO_PROCESS, 0, -20);
}

/*
 * Purpose:
 *   Serialize memory-visible effects around cache operations and probes.
 */
void nb_full_fence(void)
{
    asm volatile("fence rw,rw" ::: "memory");
}

/*
 * Purpose:
 *   Open the board-specific cache_ops device.
 */
int nb_open_cache_ops(void)
{
    return open("/dev/cache_ops", O_RDWR);
}

/*
 * Purpose:
 *   Close the cache_ops device if it was opened.
 */
void nb_close_cache_ops(int cache_fd)
{
    if (cache_fd >= 0)
        close(cache_fd);
}

/*
 * Purpose:
 *   Make the I-cache cold before a victim window.
 *
 * How it works:
 *   The board exposes ICACHE.IALL through /dev/cache_ops. The split IF/ID/EX
 *   programs intentionally use the same board mechanism to keep the setup easy
 *   to review.
 */
int nb_icache_iall(int cache_fd)
{
    if (cache_fd < 0)
        return -1;
    if (ioctl(cache_fd, CACHE_OP_ICACHE_IALL, 0) != 0)
        return -1;
    nb_full_fence();
    asm volatile("fence.i" ::: "memory");
    return 0;
}

/*
 * Purpose:
 *   Flush one D-cache line so the EX-stage program can detect reloads.
 *
 * How it works:
 *   Preferred path is the CIVA ioctl. If that fails, we fall back to the same
 *   user-mode T-Head CIVA encoding already used elsewhere in this repository.
 */
int nb_dcache_flush_line(int cache_fd, void *addr)
{
    const unsigned long va = (unsigned long)(uintptr_t)addr;

    nb_full_fence();
    if (cache_fd >= 0 && ioctl(cache_fd, CACHE_OP_DCACHE_CIVA, va) == 0) {
        nb_full_fence();
        return 0;
    }

    asm volatile(
        "xor a7, a7, a7\n"
        "add a7, a7, %0\n"
        ".long 0x278800b\n"
        :
        : "r"(addr)
        : "a7", "memory");
    nb_full_fence();
    return 0;
}

/*
 * Purpose:
 *   Time one direct function call with the currently selected timer source.
 *
 * How it works:
 *   One function call is placed between two timer reads. The return value is
 *   fed into an empty asm so the compiler cannot remove the call.
 */
uint64_t nb_time_call(const struct timer_ctx *timer, nb_stage_fn_t fn, uint64_t x)
{
    uint64_t t0, t1;

    nb_full_fence();
    t0 = timer_read(timer);
    x = fn(x);
    nb_full_fence();
    t1 = timer_read(timer);
    asm volatile("" : : "r"(x) : "memory");
    return t1 - t0;
}

/*
 * Purpose:
 *   Time one byte reload with the currently selected timer source.
 */
uint64_t nb_time_reload_u8(const struct timer_ctx *timer, const volatile uint8_t *p)
{
    uint64_t t0, t1;
    volatile uint8_t v;

    nb_full_fence();
    t0 = timer_read(timer);
    v = *p;
    nb_full_fence();
    t1 = timer_read(timer);
    asm volatile("" : : "r"(v) : "memory");
    return t1 - t0;
}

static long nb_perf_event_open_local(struct perf_event_attr *attr)
{
    return syscall(SYS_perf_event_open, attr, 0, -1, -1, 0);
}

/*
 * Purpose:
 *   Open one RAW PMU counter used by the ID/EX stage experiments.
 *
 * How it works:
 *   We program a disabled, user-only raw counter. The split stage programs only
 *   need a few individual counters, so a tiny wrapper is sufficient.
 */
int nb_perf_counter_open(struct nb_perf_counter *ctr, uint64_t raw_config, const char *name)
{
    struct perf_event_attr attr;
    int fd;

    if (!ctr)
        return -1;

    memset(ctr, 0, sizeof(*ctr));
    memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = PERF_TYPE_RAW;
    attr.config = raw_config;
    attr.disabled = 1;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;
    attr.exclude_idle = 1;

    fd = (int)nb_perf_event_open_local(&attr);
    ctr->name = name;
    ctr->raw_config = raw_config;
    ctr->fd = fd;
    ctr->available = (fd >= 0);
    return fd;
}

/*
 * Purpose:
 *   Close a previously opened RAW PMU counter.
 */
void nb_perf_counter_close(struct nb_perf_counter *ctr)
{
    if (!ctr)
        return;
    if (ctr->fd >= 0)
        close(ctr->fd);
    ctr->fd = -1;
    ctr->available = 0;
}

/*
 * Purpose:
 *   Reset and enable a counter immediately before the counted scenario window.
 */
void nb_perf_counter_reset_enable(struct nb_perf_counter *ctr)
{
    if (!ctr || ctr->fd < 0)
        return;
    (void)ioctl(ctr->fd, PERF_EVENT_IOC_RESET, 0);
    (void)ioctl(ctr->fd, PERF_EVENT_IOC_ENABLE, 0);
}

/*
 * Purpose:
 *   Stop a counter and read the value accumulated in the current window.
 *
 * How it works:
 *   On this platform perf reads may expose a synthetic bit63 flag. Clearing it
 *   matches the existing handling already used in this repository.
 */
uint64_t nb_perf_counter_disable_read(struct nb_perf_counter *ctr)
{
    uint64_t v = 0;

    if (!ctr || ctr->fd < 0)
        return 0;
    (void)ioctl(ctr->fd, PERF_EVENT_IOC_DISABLE, 0);
    if (read(ctr->fd, &v, sizeof(v)) != (ssize_t)sizeof(v))
        return 0;
    return v & ~(1ull << 63);
}

/*
 * Purpose:
 *   Print one address with the geometry bits we inspect during review.
 *
 * How it works:
 *   We expose the raw address plus:
 *   - I-cache set index: ((VA >> 6) & 0x1ff)
 *   - fetch packet index: ((VA >> 4) & 0x3)
 *   - line offset:        (VA & 0x3f)
 */
void nb_print_addr_short(const char *name, const void *addr)
{
    const uintptr_t a = (uintptr_t)addr;

    printf("%-24s\t0x%016llx\tset=%3u\tpkt=%u\toff=%2u\n",
           name,
           (unsigned long long)a,
           (unsigned)((a >> 6) & 0x1ffU),
           (unsigned)((a >> 4) & 0x3U),
           (unsigned)(a & 0x3fU));
}


/*
 * Purpose:
 *   Print the BTB-source geometry used by the alias-aware stage experiments.
 *
 * How it works:
 *   The latest reverse-engineering result on this board is closest to:
 *     idx10 ~= PC[12:3]
 *     row9  ~= PC[11:3]
 *   so we print those fields directly together with low3/line-offset.
 */
void nb_print_addr_btb(const char *name, const void *addr)
{
    const uintptr_t a = (uintptr_t)addr;

    printf("%-24s	0x%016llx	idx10=0x%03x	row9=0x%03x	low3=%u	off=%2u\n",
           name,
           (unsigned long long)a,
           (unsigned)((a >> 3) & 0x3ffU),
           (unsigned)((a >> 3) & 0x1ffU),
           (unsigned)(a & 0x7U),
           (unsigned)(a & 0x3fU));
}

#else

const char *nb_victim_kind_name(enum nb_victim_kind kind)
{
    (void)kind;
    return "unknown";
}

enum timer_backend nb_parse_timer_choice(const char *name, int *ok)
{
    (void)name;
    if (ok)
        *ok = 0;
    return (enum timer_backend)-1;
}

int nb_timer_init_choice(struct timer_ctx *timer, enum timer_backend choice)
{
    (void)timer;
    (void)choice;
    return -1;
}

void nb_pin_cpu0_realtime(void) {}
void nb_full_fence(void) {}
int nb_open_cache_ops(void) { return -1; }
void nb_close_cache_ops(int cache_fd) { (void)cache_fd; }
int nb_icache_iall(int cache_fd) { (void)cache_fd; return -1; }
int nb_dcache_flush_line(int cache_fd, void *addr) { (void)cache_fd; (void)addr; return -1; }
uint64_t nb_time_call(const struct timer_ctx *timer, nb_stage_fn_t fn, uint64_t x)
{ (void)timer; return fn ? fn(x) : 0; }
uint64_t nb_time_reload_u8(const struct timer_ctx *timer, const volatile uint8_t *p)
{ (void)timer; return p ? *p : 0; }
int nb_perf_counter_open(struct nb_perf_counter *ctr, uint64_t raw_config, const char *name)
{ (void)ctr; (void)raw_config; (void)name; return -1; }
void nb_perf_counter_close(struct nb_perf_counter *ctr) { (void)ctr; }
void nb_perf_counter_reset_enable(struct nb_perf_counter *ctr) { (void)ctr; }
uint64_t nb_perf_counter_disable_read(struct nb_perf_counter *ctr) { (void)ctr; return 0; }
void nb_print_addr_short(const char *name, const void *addr) { (void)name; (void)addr; }
void nb_print_addr_btb(const char *name, const void *addr) { (void)name; (void)addr; }

#endif
