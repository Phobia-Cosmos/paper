#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "cache_ops_abi.h"
#include "timer_backend.h"

#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>

/*
 * I-cache eviction-set experiment.
 *
 * Build two sets with identical call counts:
 * - conflict set: same-index code blocks (32KB spaced from victim)
 * - control  set: different-index blocks (group shifted by 16KB)
 *
 * We print conflict-control delta to highlight victim-set replacement cost.
 */

static volatile uint64_t g_sink;

#ifdef __riscv

typedef uint64_t (*ic_fn_t)(uint64_t);

/*
 * 调用函数会触发取指，首次通常经历 I-cache miss，随后命中；是否“都装入”取决于执行路径。
 * 这里每个块是 4 条 addi + 1 条 ret（非压缩时约 20B），并不是一个完整 64B cache line。
 */
__asm__(
".text\n"
".align 15\n"
".global ic_victim\n"
"ic_victim:\n"
"addi a0, a0, 1\n"
"addi a0, a0, 3\n"
"addi a0, a0, 5\n"
"addi a0, a0, 7\n"
"ret\n"
".space 32768\n"
".global ic_conf0\n"
"ic_conf0:\n"
"addi a0, a0, 11\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
"ret\n"
".space 32768\n"
".global ic_conf1\n"
"ic_conf1:\n"
"addi a0, a0, 23\n"
"addi a0, a0, 29\n"
"addi a0, a0, 31\n"
"addi a0, a0, 37\n"
"ret\n"
".space 32768\n"
".global ic_conf2\n"
"ic_conf2:\n"
"addi a0, a0, 41\n"
"addi a0, a0, 43\n"
"addi a0, a0, 47\n"
"addi a0, a0, 53\n"
"ret\n"
".space 32768\n"
".global ic_conf3\n"
"ic_conf3:\n"
"addi a0, a0, 59\n"
"addi a0, a0, 61\n"
"addi a0, a0, 67\n"
"addi a0, a0, 71\n"
"ret\n"
".space 32768\n"
".global ic_conf4\n"
"ic_conf4:\n"
"addi a0, a0, 73\n"
"addi a0, a0, 79\n"
"addi a0, a0, 83\n"
"addi a0, a0, 89\n"
"ret\n"
".space 32768\n"
".global ic_conf5\n"
"ic_conf5:\n"
"addi a0, a0, 97\n"
"addi a0, a0, 101\n"
"addi a0, a0, 103\n"
"addi a0, a0, 107\n"
"ret\n"
".space 16384\n"
".global ic_ctrl0\n"
"ic_ctrl0:\n"
"addi a0, a0, 2\n"
"addi a0, a0, 4\n"
"addi a0, a0, 6\n"
"addi a0, a0, 8\n"
"ret\n"
".space 32768\n"
".global ic_ctrl1\n"
"ic_ctrl1:\n"
"addi a0, a0, 10\n"
"addi a0, a0, 12\n"
"addi a0, a0, 14\n"
"addi a0, a0, 16\n"
"ret\n"
".space 32768\n"
".global ic_ctrl2\n"
"ic_ctrl2:\n"
"addi a0, a0, 18\n"
"addi a0, a0, 20\n"
"addi a0, a0, 22\n"
"addi a0, a0, 24\n"
"ret\n"
".space 32768\n"
".global ic_ctrl3\n"
"ic_ctrl3:\n"
"addi a0, a0, 26\n"
"addi a0, a0, 28\n"
"addi a0, a0, 30\n"
"addi a0, a0, 32\n"
"ret\n"
".space 32768\n"
".global ic_ctrl4\n"
"ic_ctrl4:\n"
"addi a0, a0, 34\n"
"addi a0, a0, 36\n"
"addi a0, a0, 38\n"
"addi a0, a0, 40\n"
"ret\n"
".space 32768\n"
".global ic_ctrl5\n"
"ic_ctrl5:\n"
"addi a0, a0, 42\n"
"addi a0, a0, 44\n"
"addi a0, a0, 46\n"
"addi a0, a0, 48\n"
"ret\n"
);

extern uint64_t ic_victim(uint64_t);
extern uint64_t ic_conf0(uint64_t);
extern uint64_t ic_conf1(uint64_t);
extern uint64_t ic_conf2(uint64_t);
extern uint64_t ic_conf3(uint64_t);
extern uint64_t ic_conf4(uint64_t);
extern uint64_t ic_conf5(uint64_t);
extern uint64_t ic_ctrl0(uint64_t);
extern uint64_t ic_ctrl1(uint64_t);
extern uint64_t ic_ctrl2(uint64_t);
extern uint64_t ic_ctrl3(uint64_t);
extern uint64_t ic_ctrl4(uint64_t);
extern uint64_t ic_ctrl5(uint64_t);

static int open_cache_ops(void)
{
    int fd = open("/dev/cache_ops", O_RDWR);
    if (fd < 0)
        return -1;
    return fd;
}

/*
 * 优先用 /dev/cache_ops 做全局 I-cache flush（实验可控）；fence.i 仅保证本 hart 取指一致性，
 * 不等价于“全级别全路失效”。两者叠加可兼顾可移植性和确定性。
 */
static void maybe_flush_icache(int cache_fd, int flush_enable)
{
    if (flush_enable && cache_fd >= 0)
        (void)ioctl(cache_fd, CACHE_OP_ICACHE_IALL, 0);
    asm volatile("fence.i" ::: "memory");
}

static uint64_t run_ic_mode(const struct timer_ctx *timer,
                            ic_fn_t const *evset,
                            int evict_n,
                            int loops)
{
    uint64_t t0, t1;
    uint64_t acc = 1;

    t0 = timer_read(timer);
    for (int i = 0; i < loops; i++) {
        /*
         * Prime victim set with victim + conf0, then apply candidate set,
         * and finally probe victim latency impact.
         */
        acc = ic_victim(acc);
        acc = ic_conf0(acc);
        for (int j = 0; j < evict_n; j++)
        /* acc 是数据依赖链输入，避免编译器优化掉调用并让每次调用都真实执行。 */
            acc = evset[j](acc);
        acc = ic_victim(acc);
    }
    t1 = timer_read(timer);

    g_sink += acc;
    return t1 - t0;
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    int loops = 20000;
    int max_evict = 5;
    int flush_each_run = 0;
    int cache_fd = -1;
    ic_fn_t conf_set[] = { ic_conf1, ic_conf2, ic_conf3, ic_conf4, ic_conf5 };
    ic_fn_t ctrl_set[] = { ic_ctrl0, ic_ctrl1, ic_ctrl2, ic_ctrl3, ic_ctrl4 };

    if (argc > 1)
        loops = atoi(argv[1]);
    if (argc > 2)
        max_evict = atoi(argv[2]);
    if (argc > 3)
        flush_each_run = atoi(argv[3]) ? 1 : 0;
    if (max_evict < 0)
        max_evict = 0;
    if (max_evict > 5)
        max_evict = 5;

    if (loops <= 0) {
        fprintf(stderr, "loops must be > 0\n");
        return 1;
    }

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }

    cache_fd = open_cache_ops();

    printf("timer backend: %s\n", timer.name);
    printf("icache evset config: loops=%d max_evict=%d flush_each_run=%d\n",
           loops, max_evict, flush_each_run);
    printf("cache_ops: %s\n", (cache_fd >= 0) ? "available (/dev/cache_ops)" : "not available");
    printf("columns: evict_n, conflict_ticks, control_ticks, delta, delta_per_loop\n");

    for (int n = 0; n <= max_evict; n++) {
        uint64_t conf_ticks;
        uint64_t ctrl_ticks;
        int64_t delta;
        double delta_per_loop;

        maybe_flush_icache(cache_fd, flush_each_run);
        conf_ticks = run_ic_mode(&timer, conf_set, n, loops);

        maybe_flush_icache(cache_fd, flush_each_run);
        ctrl_ticks = run_ic_mode(&timer, ctrl_set, n, loops);

        delta = (int64_t)conf_ticks - (int64_t)ctrl_ticks;
        delta_per_loop = (double)delta / (double)loops;
        printf("%d,%" PRIu64 ",%" PRIu64 ",%" PRId64 ",%.6f\n",
               n, conf_ticks, ctrl_ticks, delta, delta_per_loop);
    }

    if (cache_fd >= 0)
        close(cache_fd);
    timer_close(&timer);
    return 0;
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
