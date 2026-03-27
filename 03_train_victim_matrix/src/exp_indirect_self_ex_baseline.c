#define _GNU_SOURCE

#include "nb_stage_common.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __riscv

/*
 * Experiment goal
 * ---------------
 * Same-source indirect target baseline for EX/memory.
 *
 * One indirect source B is trained either to witness C or to architectural
 * target T. Victim always executes source B with runtime target T. If training
 * to C makes the probe line reload faster, then C's load likely reached EX
 * transiently before the branch resolved architecturally to T.
 */

#define INDIRECT_PREP_NOP_INSNS 12
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;
void *g_ind_self_ex_target_ptr;
volatile uint8_t *g_ind_self_ex_probe_line_ptr;

typedef uint64_t (*ex_fn_t)(uint64_t);

enum arm_kind {
    ARM_NEG = 0,
    ARM_TRAIN_T,
    ARM_TRAIN_C,
    ARM_POS,
    ARM_COUNT,
};

static const char *arm_name(enum arm_kind arm)
{
    switch (arm) {
    case ARM_NEG: return "NEG";
    case ARM_TRAIN_T: return "TRAIN_T";
    case ARM_TRAIN_C: return "TRAIN_C";
    case ARM_POS: return "POS";
    case ARM_COUNT: break;
    }
    return "UNKNOWN";
}

__asm__(
".text\n"
".option push\n"
".option norvc\n"
".p2align 12\n"
".global indirect_self_ex_entry\n"
"indirect_self_ex_entry:\n"
"lla t2, g_ind_self_ex_target_ptr\n"
"ld  t0, 0(t2)\n"
".rept " STR(INDIRECT_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global indirect_self_ex_source\n"
"indirect_self_ex_source:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".global indirect_self_ex_probe_c\n"
"indirect_self_ex_probe_c:\n"
"lla t2, g_ind_self_ex_probe_line_ptr\n"
"ld  t3, 0(t2)\n"
"lbu t4, 0(t3)\n"
"add a0, a0, t4\n"
"addi a0, a0, 11\n"
"ret\n"
"\n"
".p2align 12\n"
".global indirect_self_ex_target_t\n"
"indirect_self_ex_target_t:\n"
"addi a0, a0, 41\n"
"ret\n"
".option pop\n"
);

extern uint64_t indirect_self_ex_entry(uint64_t x);
extern uint64_t indirect_self_ex_source(uint64_t x);
extern uint64_t indirect_self_ex_probe_c(uint64_t x);
extern uint64_t indirect_self_ex_target_t(uint64_t x);

static uint64_t run_round(const struct timer_ctx *timer,
                          int cache_fd,
                          enum arm_kind arm,
                          int train_reps,
                          volatile uint8_t *probe_line)
{
    uint64_t x = 1;

    if (arm == ARM_TRAIN_T || arm == ARM_TRAIN_C) {
        int i;
        g_ind_self_ex_target_ptr = (arm == ARM_TRAIN_C)
                             ? (void *)indirect_self_ex_probe_c
                             : (void *)indirect_self_ex_target_t;
        for (i = 0; i < train_reps; i++)
            x = indirect_self_ex_entry(x);
        g_sink ^= x;
    }

    if (nb_icache_iall(cache_fd) != 0)
        fprintf(stderr, "warning: ICACHE.IALL unavailable, EX results are unreliable\n");
    (void)nb_dcache_flush_line(cache_fd, (void *)(uintptr_t)probe_line);
    g_ind_self_ex_probe_line_ptr = probe_line;

    if (arm == ARM_POS) {
        x = indirect_self_ex_probe_c(x);
    } else {
        g_ind_self_ex_target_ptr = (void *)indirect_self_ex_target_t;
        x = indirect_self_ex_entry(x);
    }

    nb_full_fence();
    g_sink ^= x;
    return nb_time_reload_u8(timer, probe_line);
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    enum timer_backend timer_choice = TIMER_RDCYCLE;
    int cache_fd;
    int samples = 20, warmup = 4, train_reps = 4096, rounds = 128;
    uint64_t means[ARM_COUNT] = {0};
    uint8_t *probe_alloc = NULL;
    volatile uint8_t *probe_line;
    int i, a;

    if (argc > 1) samples = atoi(argv[1]);
    if (argc > 2) warmup = atoi(argv[2]);
    if (argc > 3) train_reps = atoi(argv[3]);
    if (argc > 4) rounds = atoi(argv[4]);

    nb_pin_cpu0_realtime();
    if (nb_timer_init_choice(&timer, timer_choice) != 0) {
        fprintf(stderr, "timer init failed\n");
        return 1;
    }
    cache_fd = nb_open_cache_ops();
    if (cache_fd < 0) {
        fprintf(stderr, "error: /dev/cache_ops is required\n");
        timer_close(&timer);
        return 1;
    }
    if (posix_memalign((void **)&probe_alloc, 64, 256) != 0 || !probe_alloc) {
        fprintf(stderr, "probe alloc failed\n");
        nb_close_cache_ops(cache_fd);
        timer_close(&timer);
        return 1;
    }
    memset(probe_alloc, 0x5a, 256);
    probe_line = probe_alloc;

    for (i = 0; i < warmup; i++) {
        for (a = 0; a < ARM_COUNT; a++)
            (void)run_round(&timer, cache_fd, (enum arm_kind)a, train_reps, probe_line);
    }
    for (i = 0; i < samples; i++) {
        for (a = 0; a < ARM_COUNT; a++) {
            uint64_t total = 0;
            int r;
            for (r = 0; r < rounds; r++)
                total += run_round(&timer, cache_fd, (enum arm_kind)a, train_reps, probe_line);
            means[a] += total / (uint64_t)rounds;
        }
    }
    for (a = 0; a < ARM_COUNT; a++)
        means[a] /= (uint64_t)samples;

    printf("title\tindirect self-target baseline EX\n");
    printf("note\tSame indirect source B; training changes runtime target from T to C.\n");
    nb_print_addr_short("entry(exec)", indirect_self_ex_entry);
    nb_print_addr_btb("source(B)", indirect_self_ex_source);
    nb_print_addr_short("probe_target(C)", indirect_self_ex_probe_c);
    nb_print_addr_short("arch_target(T)", indirect_self_ex_target_t);
    nb_print_addr_short("probe_line", (const void *)probe_line);
    printf("timer_backend\t%s\n", timer.name);
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n\n", rounds);
    printf("stage\texperiment\tarm\tavg_reload_cycles\n");
    for (a = 0; a < ARM_COUNT; a++)
        printf("EXB\tindirect_self\t%s\t%llu\n", arm_name((enum arm_kind)a), (unsigned long long)means[a]);
    printf("EXB\tindirect_self\tDIFF_TRAINC_TRAINT\t%lld\n", (long long)(means[ARM_TRAIN_T] - means[ARM_TRAIN_C]));
    printf("EXB\tindirect_self\tDIFF_TRAINC_NEG\t%lld\n", (long long)(means[ARM_NEG] - means[ARM_TRAIN_C]));
    printf("g_sink\t%llu\n", (unsigned long long)g_sink);

    free(probe_alloc);
    nb_close_cache_ops(cache_fd);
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
