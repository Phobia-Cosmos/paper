#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "timer_backend.h"

#include <inttypes.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

// TODO:我看不懂这个文件的目的 为什么选择这三个地址 连BTB等结构都没确定 为什么可以选择地址？先移动吧
/* 这是一个前端/I-cache 可观测性的微基准：通过 same(A)、alt(A/B)、thrash(A/B/C) 三种调用模式，
 * 快速判断前端压力和 I-cache set pressure 是否能在时间上显化。它不是主线 PP 程序必需品，但作为 sanity-check
 * 很有用；若后续目录瘦身，可把它移到 helpers/microbench，而不是放在主线实验入口里。 */

static volatile uint64_t g_sink;

#ifdef __riscv

typedef uint64_t (*fe_block_fn)(uint64_t);

__asm__(
".text\n"
".align 15\n"
".global fe_block_a\n"
"fe_block_a:\n"
"addi a0, a0, 1\n"
"addi a0, a0, 3\n"
"addi a0, a0, 5\n"
"addi a0, a0, 7\n"
"addi a0, a0, 11\n"
"ret\n"
".space 32768\n"
".global fe_block_b\n"
"fe_block_b:\n"
"addi a0, a0, 2\n"
"addi a0, a0, 4\n"
"addi a0, a0, 6\n"
"addi a0, a0, 8\n"
"addi a0, a0, 10\n"
"ret\n"
".space 32768\n"
".global fe_block_c\n"
"fe_block_c:\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
"addi a0, a0, 23\n"
"addi a0, a0, 29\n"
"ret\n"
".global fe_skip_trap\n"
"fe_skip_trap:\n"
"j 1f\n"
"ebreak\n"
"1:\n"
"ret\n"
);

extern uint64_t fe_block_a(uint64_t);
extern uint64_t fe_block_b(uint64_t);
extern uint64_t fe_block_c(uint64_t);
extern void fe_skip_trap(void);

static sigjmp_buf g_trap_env;
static volatile sig_atomic_t g_trap_active;
static volatile sig_atomic_t g_trap_count;

static void trap_handler(int sig)
{
    (void)sig;
    g_trap_count++;
    if (g_trap_active)
        siglongjmp(g_trap_env, 1);
}

static uint64_t run_call_pattern(fe_block_fn f0, fe_block_fn f1, fe_block_fn f2,
                                 int mode, int calls)
{
    uint64_t acc = 1;

    for (int i = 0; i < calls; i++) {
        if (mode == 0) {
            acc = f0(acc);
        } else if (mode == 1) {
            acc = ((i & 1) == 0) ? f0(acc) : f1(acc);
        } else {
            int k = i % 3;
            if (k == 0)
                acc = f0(acc);
            else if (k == 1)
                acc = f1(acc);
            else
                acc = f2(acc);
        }
    }

    g_sink += acc;
    return acc;
}

static uint64_t measure_pattern(const struct timer_ctx *timer, int mode, int calls, int samples)
{
    uint64_t total = 0;

    for (int i = 0; i < samples; i++) {
        uint64_t t0 = timer_read(timer);
        run_call_pattern(fe_block_a, fe_block_b, fe_block_c, mode, calls);
        uint64_t t1 = timer_read(timer);
        total += (t1 - t0);
    }

    return total / (uint64_t)samples;
}

static void probe_skip_trap_arch_safety(int loops)
{
    struct sigaction sa;
    struct sigaction old_trap;
    struct sigaction old_ill;

    g_trap_count = 0;

    sa.sa_handler = trap_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGTRAP, &sa, &old_trap);
    sigaction(SIGILL, &sa, &old_ill);

    g_trap_active = 1;
    for (int i = 0; i < loops; i++) {
        if (sigsetjmp(g_trap_env, 1) == 0)
            fe_skip_trap();
    }
    g_trap_active = 0;

    sigaction(SIGTRAP, &old_trap, NULL);
    sigaction(SIGILL, &old_ill, NULL);

    printf("skip-over-trap probe: loops=%d traps=%d (expect 0)\n", loops, (int)g_trap_count);
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    int calls = 300000;
    int samples = 40;

    if (argc > 1)
        calls = atoi(argv[1]);
    if (argc > 2)
        samples = atoi(argv[2]);

    if (timer_init(&timer) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }

    printf("timer backend: %s\n", timer.name);
    printf("call samples=%d calls_per_sample=%d\n", samples, calls);

    probe_skip_trap_arch_safety(10000);

    {
        uint64_t same = measure_pattern(&timer, 0, calls, samples);
        uint64_t ab = measure_pattern(&timer, 1, calls, samples);
        uint64_t abc = measure_pattern(&timer, 2, calls, samples);

        printf("pattern same(A) avg_ticks=%" PRIu64 "\n", same);
        printf("pattern alt(A/B) avg_ticks=%" PRIu64 "\n", ab);
        printf("pattern thrash(A/B/C) avg_ticks=%" PRIu64 "\n", abc);
        printf("note: A/B/A/B vs A/B/C differences indicate frontend predictor+I$ set pressure effects.\n");
    }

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
