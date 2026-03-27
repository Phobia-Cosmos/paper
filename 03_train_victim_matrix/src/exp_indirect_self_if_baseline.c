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
 * This is the first real target-prediction baseline.
 *
 * We use one single indirect branch source B. Training and victim both execute
 * the same source instruction; only the runtime target register changes.
 *
 * Arms:
 *   NEG      : no training, victim uses architectural target T
 *   TRAIN_T  : train source B to target T, then victim uses T
 *   TRAIN_C  : train source B to witness target C, then victim uses T
 *   POS      : execute witness target C architecturally
 *
 * Interpretation:
 *   If TRAIN_C makes probe(C) faster than TRAIN_T / NEG, then the same indirect
 *   source B has retained target C in the target predictor and victim likely
 *   fetched C transiently before resolving to T.
 */

#define INDIRECT_PREP_NOP_INSNS 12
#define IF_WITNESS_GROUPS 16
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;
void *g_ind_self_if_target_ptr;

typedef uint64_t (*if_fn_t)(uint64_t);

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
".global indirect_self_if_entry\n"
"indirect_self_if_entry:\n"
"lla t2, g_ind_self_if_target_ptr\n"
"ld  t0, 0(t2)\n"
".rept " STR(INDIRECT_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global indirect_self_if_source\n"
"indirect_self_if_source:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".global indirect_self_if_probe_c\n"
"indirect_self_if_probe_c:\n"
".rept " STR(IF_WITNESS_GROUPS) "\n"
"addi a0, a0, 11\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global indirect_self_if_target_t\n"
"indirect_self_if_target_t:\n"
".rept 8\n"
"addi a0, a0, 41\n"
"addi a0, a0, 43\n"
".endr\n"
"ret\n"
".option pop\n"
);

extern uint64_t indirect_self_if_entry(uint64_t x);
extern uint64_t indirect_self_if_source(uint64_t x);
extern uint64_t indirect_self_if_probe_c(uint64_t x);
extern uint64_t indirect_self_if_target_t(uint64_t x);

static uint64_t run_round(const struct timer_ctx *timer,
                          int cache_fd,
                          enum arm_kind arm,
                          int train_reps)
{
    uint64_t x = 1;

    if (arm == ARM_TRAIN_T || arm == ARM_TRAIN_C) {
        int i;
        g_ind_self_if_target_ptr = (arm == ARM_TRAIN_C)
                             ? (void *)indirect_self_if_probe_c
                             : (void *)indirect_self_if_target_t;
        for (i = 0; i < train_reps; i++)
            x = indirect_self_if_entry(x);
        g_sink ^= x;
    }

    if (nb_icache_iall(cache_fd) != 0)
        fprintf(stderr, "warning: ICACHE.IALL unavailable, IF results are unreliable\n");

    if (arm == ARM_POS) {
        x = indirect_self_if_probe_c(x);
    } else {
        g_ind_self_if_target_ptr = (void *)indirect_self_if_target_t;
        x = indirect_self_if_entry(x);
    }

    nb_full_fence();
    g_sink ^= x;
    return nb_time_call(timer, indirect_self_if_probe_c, x);
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    enum timer_backend timer_choice = TIMER_RDCYCLE;
    int cache_fd;
    int samples = 20, warmup = 4, train_reps = 4096, rounds = 128;
    uint64_t means[ARM_COUNT] = {0};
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

    for (i = 0; i < warmup; i++) {
        for (a = 0; a < ARM_COUNT; a++)
            (void)run_round(&timer, cache_fd, (enum arm_kind)a, train_reps);
    }
    for (i = 0; i < samples; i++) {
        for (a = 0; a < ARM_COUNT; a++) {
            uint64_t total = 0;
            int r;
            for (r = 0; r < rounds; r++)
                total += run_round(&timer, cache_fd, (enum arm_kind)a, train_reps);
            means[a] += total / (uint64_t)rounds;
        }
    }
    for (a = 0; a < ARM_COUNT; a++)
        means[a] /= (uint64_t)samples;

    printf("title\tindirect self-target baseline IF\n");
    printf("note\tSame indirect source B; training changes runtime target from T to C.\n");
    nb_print_addr_short("entry(exec)", indirect_self_if_entry);
    nb_print_addr_btb("source(B)", indirect_self_if_source);
    nb_print_addr_short("probe_target(C)", indirect_self_if_probe_c);
    nb_print_addr_short("arch_target(T)", indirect_self_if_target_t);
    printf("timer_backend\t%s\n", timer.name);
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n\n", rounds);
    printf("stage\texperiment\tarm\tavg_if_cycles\n");
    for (a = 0; a < ARM_COUNT; a++)
        printf("IFB\tindirect_self\t%s\t%llu\n", arm_name((enum arm_kind)a), (unsigned long long)means[a]);
    printf("IFB\tindirect_self\tDIFF_TRAINC_TRAINT\t%lld\n", (long long)(means[ARM_TRAIN_T] - means[ARM_TRAIN_C]));
    printf("IFB\tindirect_self\tDIFF_TRAINC_NEG\t%lld\n", (long long)(means[ARM_NEG] - means[ARM_TRAIN_C]));
    printf("g_sink\t%llu\n", (unsigned long long)g_sink);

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
