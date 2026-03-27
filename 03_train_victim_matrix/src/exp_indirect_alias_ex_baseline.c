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
 * Cross-source indirect training -> indirect victim, EX-side baseline.
 *
 * Training uses real indirect branches at three source addresses:
 *   CONTROL : different idx10 and different row9 from victim source B
 *   ROW9    : same row9 only
 *   EXACT   : same full idx10
 *
 * All training sources jump to the same witness target C.
 * Victim source B jumps architecturally to T.
 *
 * If EXACT makes probe-line reload faster than CONTROL / ROW9, then a real
 * indirect-branch training source is influencing the victim source through the
 * target predictor, and witness C likely reached EX transiently.
 */

#define INDIRECT_PREP_NOP_INSNS 12
#define PAD_EXACT_TO_CONTROL_NOPINS 496
#define PAD_CONTROL_TO_ROW9_NOPINS 496
#define PAD_ROW9_TO_VICTIM_NOPINS 1008
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;
void *g_ind_alias_train_target_ptr;
void *g_ind_alias_victim_target_ptr;
volatile uint8_t *g_ind_alias_probe_line_ptr;

typedef uint64_t (*fn_t)(uint64_t);

enum arm_kind {
    ARM_NEG = 0,
    ARM_CONTROL,
    ARM_ROW9,
    ARM_EXACT,
    ARM_POS,
    ARM_COUNT,
};

static const char *arm_name(enum arm_kind arm)
{
    switch (arm) {
    case ARM_NEG: return "NEG";
    case ARM_CONTROL: return "CONTROL";
    case ARM_ROW9: return "ROW9";
    case ARM_EXACT: return "EXACT";
    case ARM_POS: return "POS";
    case ARM_COUNT: break;
    }
    return "UNKNOWN";
}

__asm__(
".text\n"
".option push\n"
".option norvc\n"
".p2align 13\n"
"ind_alias_group_base:\n"
".global train_ind_alias_exact_entry\n"
"train_ind_alias_exact_entry:\n"
"lla t2, g_ind_alias_train_target_ptr\n"
"ld  t0, 0(t2)\n"
".rept " STR(INDIRECT_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ind_alias_exact_source\n"
"train_ind_alias_exact_source:\n"
"jalr x0, t0, 0\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".global train_ind_alias_control_entry\n"
"train_ind_alias_control_entry:\n"
"lla t2, g_ind_alias_train_target_ptr\n"
"ld  t0, 0(t2)\n"
".rept " STR(INDIRECT_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ind_alias_control_source\n"
"train_ind_alias_control_source:\n"
"jalr x0, t0, 0\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".global train_ind_alias_row9_entry\n"
"train_ind_alias_row9_entry:\n"
"lla t2, g_ind_alias_train_target_ptr\n"
"ld  t0, 0(t2)\n"
".rept " STR(INDIRECT_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ind_alias_row9_source\n"
"train_ind_alias_row9_source:\n"
"jalr x0, t0, 0\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".global victim_ind_alias_entry\n"
"victim_ind_alias_entry:\n"
"lla t2, g_ind_alias_victim_target_ptr\n"
"ld  t0, 0(t2)\n"
".rept " STR(INDIRECT_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ind_alias_source\n"
"victim_ind_alias_source:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".global ind_alias_probe_c\n"
"ind_alias_probe_c:\n"
"lla t2, g_ind_alias_probe_line_ptr\n"
"ld  t3, 0(t2)\n"
"lbu t4, 0(t3)\n"
"add a0, a0, t4\n"
"addi a0, a0, 11\n"
"ret\n"
"\n"
".p2align 12\n"
".global ind_alias_target_t\n"
"ind_alias_target_t:\n"
"addi a0, a0, 41\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_ind_alias_exact_entry(uint64_t x);
extern uint64_t train_ind_alias_exact_source(uint64_t x);
extern uint64_t train_ind_alias_control_entry(uint64_t x);
extern uint64_t train_ind_alias_control_source(uint64_t x);
extern uint64_t train_ind_alias_row9_entry(uint64_t x);
extern uint64_t train_ind_alias_row9_source(uint64_t x);
extern uint64_t victim_ind_alias_entry(uint64_t x);
extern uint64_t victim_ind_alias_source(uint64_t x);
extern uint64_t ind_alias_probe_c(uint64_t x);
extern uint64_t ind_alias_target_t(uint64_t x);

static fn_t train_fn(enum arm_kind arm)
{
    switch (arm) {
    case ARM_CONTROL: return train_ind_alias_control_entry;
    case ARM_ROW9: return train_ind_alias_row9_entry;
    case ARM_EXACT: return train_ind_alias_exact_entry;
    case ARM_NEG:
    case ARM_POS:
    case ARM_COUNT:
    default:
        return NULL;
    }
}

static const void *train_source_addr(enum arm_kind arm)
{
    switch (arm) {
    case ARM_CONTROL: return train_ind_alias_control_source;
    case ARM_ROW9: return train_ind_alias_row9_source;
    case ARM_EXACT: return train_ind_alias_exact_source;
    case ARM_NEG:
    case ARM_POS:
    case ARM_COUNT:
    default:
        return NULL;
    }
}

static uint64_t run_round(const struct timer_ctx *timer,
                          int cache_fd,
                          enum arm_kind arm,
                          int train_reps,
                          volatile uint8_t *probe_line)
{
    uint64_t x = 1;
    fn_t tf = train_fn(arm);

    if (tf) {
        int i;
        g_ind_alias_train_target_ptr = (void *)ind_alias_probe_c;
        for (i = 0; i < train_reps; i++)
            x = tf(x);
        g_sink ^= x;
    }

    if (nb_icache_iall(cache_fd) != 0)
        fprintf(stderr, "warning: ICACHE.IALL unavailable, EX results are unreliable\n");
    (void)nb_dcache_flush_line(cache_fd, (void *)(uintptr_t)probe_line);
    g_ind_alias_probe_line_ptr = probe_line;

    if (arm == ARM_POS) {
        x = ind_alias_probe_c(x);
    } else {
        g_ind_alias_victim_target_ptr = (void *)ind_alias_target_t;
        x = victim_ind_alias_entry(x);
    }

    nb_full_fence();
    g_sink ^= x;
    return nb_time_reload_u8(timer, probe_line);
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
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
    if (nb_timer_init_choice(&timer, TIMER_RDCYCLE) != 0) {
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

    printf("title\tcross-source indirect training -> indirect victim EX baseline\n");
    printf("note\tTraining uses real indirect branches at control/row9/exact source PCs.\n");
    nb_print_addr_btb("train_control", train_ind_alias_control_source);
    nb_print_addr_btb("train_row9", train_ind_alias_row9_source);
    nb_print_addr_btb("train_exact", train_ind_alias_exact_source);
    nb_print_addr_btb("victim_source(B)", victim_ind_alias_source);
    nb_print_addr_short("probe_target(C)", ind_alias_probe_c);
    nb_print_addr_short("arch_target(T)", ind_alias_target_t);
    nb_print_addr_short("probe_line", (const void *)probe_line);
    printf("timer_backend\t%s\n", timer.name);
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n\n", rounds);
    printf("stage\texperiment\tarm\tavg_reload_cycles\n");
    for (a = 0; a < ARM_COUNT; a++)
        printf("EXA\tindirect_alias\t%s\t%llu\n", arm_name((enum arm_kind)a), (unsigned long long)means[a]);
    printf("EXA\tindirect_alias\tDIFF_EXACT_CONTROL\t%lld\n", (long long)(means[ARM_CONTROL] - means[ARM_EXACT]));
    printf("EXA\tindirect_alias\tDIFF_EXACT_ROW9\t%lld\n", (long long)(means[ARM_ROW9] - means[ARM_EXACT]));
    printf("EXA\tindirect_alias\tDIFF_EXACT_NEG\t%lld\n", (long long)(means[ARM_NEG] - means[ARM_EXACT]));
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
