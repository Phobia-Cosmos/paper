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

/* 与 exp_icache_evset.c 的区别：前者比较的是“总时间 conflict vs control”，本文件则进一步做
 * ProbeCost_conf = full_conf-base_conf、ProbeCost_ctrl = full_ctrl-base_ctrl，再比较 PureDelta，尽量消掉非 probe 工作量。
 * 因此两者回答的问题不完全一样：raw 版更直观，pure 版更偏分析。当前不建议直接删掉 exp_icache_evset.c，
 * 但后续整理目录时可以把 raw 版归到 helpers，把 pure 版保留为主分析版。 */
/* 关于不同 timer/no-cache-ko 组合的数值参考，当前已整理到仓库根目录：
 *   PP_COLLISION_NUMBERS_20260323.md
 * 其中 L1/L2 在 rdcycle/rdtime/rdinstret 下的 collision vs ctrl 参考值已经给出；
 * 本文件暂不在源内重复抄一遍，以免实验参数变化后文档和代码注释脱节。 */

/*
 * "Pure" I-cache eviction measurement:
 *
 * For each evict_n, we collect:
 *  - full_conf  : victim + evict_seq(conf) + probe_victim
 *  - base_conf  : victim + evict_seq(conf)
 *  - full_ctrl  : victim + evict_seq(ctrl) + probe_victim
 *  - base_ctrl  : victim + evict_seq(ctrl)
 *
 * ProbeCost_conf = full_conf - base_conf
 * ProbeCost_ctrl = full_ctrl - base_ctrl
 * PureDelta      = ProbeCost_conf - ProbeCost_ctrl
 *
 * This subtracts most non-probe work and gives a cleaner eviction signal
 * than raw total-time comparison.
 */

static volatile uint64_t g_sink;

#ifdef __riscv

typedef uint64_t (*seq_fn_t)(uint64_t);

/*
 * .p2align 15 把关键冲突块放到 32KB 边界，便于构造“同 set 不同 tag”候选；
 * .p2align 6 对照/填充块按 64B 对齐即可。pad 组用于补齐调用数，保证 conf/ctrl 总工作量一致。
 */
__asm__(
".text\n"
".p2align 15\n"
".global icp_victim\n"
"icp_victim:\n"
"addi a0, a0, 1\n"
"addi a0, a0, 3\n"
"addi a0, a0, 5\n"
"addi a0, a0, 7\n"
"ret\n"

".p2align 15\n"
".global icp_conf0\n"
"icp_conf0:\n"
"addi a0, a0, 11\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
"ret\n"

".p2align 15\n"
".global icp_conf1\n"
"icp_conf1:\n"
"addi a0, a0, 23\n"
"addi a0, a0, 29\n"
"addi a0, a0, 31\n"
"addi a0, a0, 37\n"
"ret\n"

".p2align 15\n"
".global icp_conf2\n"
"icp_conf2:\n"
"addi a0, a0, 41\n"
"addi a0, a0, 43\n"
"addi a0, a0, 47\n"
"addi a0, a0, 53\n"
"ret\n"

".p2align 15\n"
".global icp_conf3\n"
"icp_conf3:\n"
"addi a0, a0, 59\n"
"addi a0, a0, 61\n"
"addi a0, a0, 67\n"
"addi a0, a0, 71\n"
"ret\n"

".p2align 15\n"
".global icp_conf4\n"
"icp_conf4:\n"
"addi a0, a0, 73\n"
"addi a0, a0, 79\n"
"addi a0, a0, 83\n"
"addi a0, a0, 89\n"
"ret\n"

"/* move to a clearly different set region for control/pad blocks */\n"
".space 16384\n"

".p2align 6\n"
".global icp_ctrl0\n"
"icp_ctrl0:\n"
"addi a0, a0, 2\n"
"addi a0, a0, 4\n"
"addi a0, a0, 6\n"
"addi a0, a0, 8\n"
"ret\n"

".p2align 6\n"
".global icp_ctrl1\n"
"icp_ctrl1:\n"
"addi a0, a0, 10\n"
"addi a0, a0, 12\n"
"addi a0, a0, 14\n"
"addi a0, a0, 16\n"
"ret\n"

".p2align 6\n"
".global icp_ctrl2\n"
"icp_ctrl2:\n"
"addi a0, a0, 18\n"
"addi a0, a0, 20\n"
"addi a0, a0, 22\n"
"addi a0, a0, 24\n"
"ret\n"

".p2align 6\n"
".global icp_ctrl3\n"
"icp_ctrl3:\n"
"addi a0, a0, 26\n"
"addi a0, a0, 28\n"
"addi a0, a0, 30\n"
"addi a0, a0, 32\n"
"ret\n"

".p2align 6\n"
".global icp_ctrl4\n"
"icp_ctrl4:\n"
"addi a0, a0, 34\n"
"addi a0, a0, 36\n"
"addi a0, a0, 38\n"
"addi a0, a0, 40\n"
"ret\n"

".p2align 6\n"
".global icp_pad0\n"
"icp_pad0:\n"
"addi a0, a0, 101\n"
"addi a0, a0, 103\n"
"addi a0, a0, 107\n"
"addi a0, a0, 109\n"
"ret\n"

".p2align 6\n"
".global icp_pad1\n"
"icp_pad1:\n"
"addi a0, a0, 113\n"
"addi a0, a0, 127\n"
"addi a0, a0, 131\n"
"addi a0, a0, 137\n"
"ret\n"

".p2align 6\n"
".global icp_pad2\n"
"icp_pad2:\n"
"addi a0, a0, 139\n"
"addi a0, a0, 149\n"
"addi a0, a0, 151\n"
"addi a0, a0, 157\n"
"ret\n"

".p2align 6\n"
".global icp_pad3\n"
"icp_pad3:\n"
"addi a0, a0, 163\n"
"addi a0, a0, 167\n"
"addi a0, a0, 173\n"
"addi a0, a0, 179\n"
"ret\n"

".p2align 6\n"
".global icp_pad4\n"
"icp_pad4:\n"
"addi a0, a0, 181\n"
"addi a0, a0, 191\n"
"addi a0, a0, 193\n"
"addi a0, a0, 197\n"
"ret\n"
);

extern uint64_t icp_victim(uint64_t);
extern uint64_t icp_conf0(uint64_t);
extern uint64_t icp_conf1(uint64_t);
extern uint64_t icp_conf2(uint64_t);
extern uint64_t icp_conf3(uint64_t);
extern uint64_t icp_conf4(uint64_t);
extern uint64_t icp_ctrl0(uint64_t);
extern uint64_t icp_ctrl1(uint64_t);
extern uint64_t icp_ctrl2(uint64_t);
extern uint64_t icp_ctrl3(uint64_t);
extern uint64_t icp_ctrl4(uint64_t);
extern uint64_t icp_pad0(uint64_t);
extern uint64_t icp_pad1(uint64_t);
extern uint64_t icp_pad2(uint64_t);
extern uint64_t icp_pad3(uint64_t);
extern uint64_t icp_pad4(uint64_t);

static int open_cache_ops(void)
{
    int fd = open("/dev/cache_ops", O_RDWR);
    if (fd < 0)
        return -1;
    return fd;
}

static void maybe_flush_icache(int cache_fd, int flush_enable)
{
    if (flush_enable && cache_fd >= 0)
        (void)ioctl(cache_fd, CACHE_OP_ICACHE_IALL, 0);
    asm volatile("fence.i" ::: "memory");
}

static void print_set_index(const char *name, void *p)
{
    uintptr_t a = (uintptr_t)p;
    unsigned idx = (unsigned)((a >> 6) & 0x1ff);
    unsigned off = (unsigned)(a & 0x3f);
    printf("addr %-9s = 0x%lx (idx=%u off=%u)\n", name, (unsigned long)a, idx, off);
}

static inline uint64_t seq_conf_0(uint64_t a)
{
    a = icp_pad0(a);
    a = icp_pad1(a);
    a = icp_pad2(a);
    a = icp_pad3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_conf_1(uint64_t a)
{
    a = icp_conf0(a);
    a = icp_pad1(a);
    a = icp_pad2(a);
    a = icp_pad3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_conf_2(uint64_t a)
{
    a = icp_conf0(a);
    a = icp_conf1(a);
    a = icp_pad2(a);
    a = icp_pad3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_conf_3(uint64_t a)
{
    a = icp_conf0(a);
    a = icp_conf1(a);
    a = icp_conf2(a);
    a = icp_pad3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_conf_4(uint64_t a)
{
    a = icp_conf0(a);
    a = icp_conf1(a);
    a = icp_conf2(a);
    a = icp_conf3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_conf_5(uint64_t a)
{
    a = icp_conf0(a);
    a = icp_conf1(a);
    a = icp_conf2(a);
    a = icp_conf3(a);
    a = icp_conf4(a);
    return a;
}

static inline uint64_t seq_ctrl_0(uint64_t a)
{
    a = icp_pad0(a);
    a = icp_pad1(a);
    a = icp_pad2(a);
    a = icp_pad3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_ctrl_1(uint64_t a)
{
    a = icp_ctrl0(a);
    a = icp_pad1(a);
    a = icp_pad2(a);
    a = icp_pad3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_ctrl_2(uint64_t a)
{
    a = icp_ctrl0(a);
    a = icp_ctrl1(a);
    a = icp_pad2(a);
    a = icp_pad3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_ctrl_3(uint64_t a)
{
    a = icp_ctrl0(a);
    a = icp_ctrl1(a);
    a = icp_ctrl2(a);
    a = icp_pad3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_ctrl_4(uint64_t a)
{
    a = icp_ctrl0(a);
    a = icp_ctrl1(a);
    a = icp_ctrl2(a);
    a = icp_ctrl3(a);
    a = icp_pad4(a);
    return a;
}

static inline uint64_t seq_ctrl_5(uint64_t a)
{
    a = icp_ctrl0(a);
    a = icp_ctrl1(a);
    a = icp_ctrl2(a);
    a = icp_ctrl3(a);
    a = icp_ctrl4(a);
    return a;
}

/*
 * 用 wrap_* 统一为函数指针签名，便于按 n 直接索引序列；
 * 每个序列都由 {有效块 + pad} 组成，确保不同 n 和 conf/ctrl 之间调用次数完全对齐。
 */
static uint64_t wrap_conf_0(uint64_t a) { return seq_conf_0(a); }
static uint64_t wrap_conf_1(uint64_t a) { return seq_conf_1(a); }
static uint64_t wrap_conf_2(uint64_t a) { return seq_conf_2(a); }
static uint64_t wrap_conf_3(uint64_t a) { return seq_conf_3(a); }
static uint64_t wrap_conf_4(uint64_t a) { return seq_conf_4(a); }
static uint64_t wrap_conf_5(uint64_t a) { return seq_conf_5(a); }
static uint64_t wrap_ctrl_0(uint64_t a) { return seq_ctrl_0(a); }
static uint64_t wrap_ctrl_1(uint64_t a) { return seq_ctrl_1(a); }
static uint64_t wrap_ctrl_2(uint64_t a) { return seq_ctrl_2(a); }
static uint64_t wrap_ctrl_3(uint64_t a) { return seq_ctrl_3(a); }
static uint64_t wrap_ctrl_4(uint64_t a) { return seq_ctrl_4(a); }
static uint64_t wrap_ctrl_5(uint64_t a) { return seq_ctrl_5(a); }

static uint64_t run_loop(const struct timer_ctx *timer,
                         seq_fn_t seq,
                         int loops,
                         int with_probe)
{
    uint64_t t0;
    uint64_t t1;
    uint64_t acc = 1;

    t0 = timer_read(timer);
    for (int i = 0; i < loops; i++) {
        acc = icp_victim(acc);
        acc = seq(acc);
        if (with_probe)
            acc = icp_victim(acc);
    }
    t1 = timer_read(timer);

    g_sink += acc;
    return t1 - t0;
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    int loops = 80000;
    int max_evict = 5;
    int flush_each_run = 0;
    int cache_fd = -1;
    seq_fn_t conf_seq[6] = {
        wrap_conf_0, wrap_conf_1, wrap_conf_2,
        wrap_conf_3, wrap_conf_4, wrap_conf_5
    };
    seq_fn_t ctrl_seq[6] = {
        wrap_ctrl_0, wrap_ctrl_1, wrap_ctrl_2,
        wrap_ctrl_3, wrap_ctrl_4, wrap_ctrl_5
    };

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
    printf("icache pure-evset config: loops=%d max_evict=%d flush_each_run=%d\n",
           loops, max_evict, flush_each_run);
    printf("cache_ops: %s\n", (cache_fd >= 0) ? "available (/dev/cache_ops)" : "not available");

    print_set_index("victim", (void *)icp_victim);
    print_set_index("conf0", (void *)icp_conf0);
    print_set_index("conf1", (void *)icp_conf1);
    print_set_index("conf2", (void *)icp_conf2);
    print_set_index("conf3", (void *)icp_conf3);
    print_set_index("conf4", (void *)icp_conf4);
    print_set_index("ctrl0", (void *)icp_ctrl0);
    print_set_index("ctrl1", (void *)icp_ctrl1);
    print_set_index("ctrl2", (void *)icp_ctrl2);
    print_set_index("ctrl3", (void *)icp_ctrl3);
    print_set_index("ctrl4", (void *)icp_ctrl4);

    // 这里继续保留 CSV 风格列头，原因是这份程序更适合后处理；若后续保留为主线，可再补一个 pretty-print 模式。
    printf("columns: n,full_conf,base_conf,probe_conf,full_ctrl,base_ctrl,probe_ctrl,pure_delta,pure_delta_per_loop\n");

    for (int n = 0; n <= max_evict; n++) {
        uint64_t full_conf;
        uint64_t base_conf;
        uint64_t full_ctrl;
        uint64_t base_ctrl;
        int64_t probe_conf;
        int64_t probe_ctrl;
        int64_t pure_delta;
        double pure_delta_per_loop;

        // full 表示“victim + eviction sequence + probe victim”，base 表示“victim + eviction sequence”；两者做差后得到更纯的 probe 成本。
        maybe_flush_icache(cache_fd, flush_each_run);
        full_conf = run_loop(&timer, conf_seq[n], loops, 1);
        maybe_flush_icache(cache_fd, flush_each_run);
        base_conf = run_loop(&timer, conf_seq[n], loops, 0);

        maybe_flush_icache(cache_fd, flush_each_run);
        full_ctrl = run_loop(&timer, ctrl_seq[n], loops, 1);
        maybe_flush_icache(cache_fd, flush_each_run);
        base_ctrl = run_loop(&timer, ctrl_seq[n], loops, 0);

        probe_conf = (int64_t)full_conf - (int64_t)base_conf;
        probe_ctrl = (int64_t)full_ctrl - (int64_t)base_ctrl;
        pure_delta = probe_conf - probe_ctrl;
        pure_delta_per_loop = (double)pure_delta / (double)loops;

        printf("%d,%" PRIu64 ",%" PRIu64 ",%" PRId64 ",%" PRIu64 ",%" PRIu64 ",%" PRId64 ",%" PRId64 ",%.6f\n",
               n, full_conf, base_conf, probe_conf,
               full_ctrl, base_ctrl, probe_ctrl,
               pure_delta, pure_delta_per_loop);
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
