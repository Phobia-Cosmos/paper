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
 * First self-source BHT baseline.
 *
 * We use one conditional branch source B. Training and victim both execute the
 * same source instruction; only the runtime branch outcome changes.
 *
 * Arms:
 *   NEG_T   : no training, victim actual taken
 *   TT      : train taken, victim taken
 *   TN      : train taken, victim not-taken
 *   NT      : train not-taken, victim taken
 *   NN      : train not-taken, victim not-taken
 *
 * Main signals:
 *   - RAW 0x06 : INST_BRANCH_MISPREDICT
 *   - RAW 0x07 : INST_BRANCH
 *   - rdcycle around the victim window
 */

#define LINE_END_NOP_INSNS 15
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;

typedef uint64_t (*cond_fn_t)(uint64_t, uint64_t);

enum arm_kind {
    ARM_NEG_T = 0,
    ARM_TT,
    ARM_TN,
    ARM_NT,
    ARM_NN,
    ARM_COUNT,
};

static const char *arm_name(enum arm_kind arm)
{
    switch (arm) {
    case ARM_NEG_T: return "NEG_T";
    case ARM_TT: return "TT";
    case ARM_TN: return "TN";
    case ARM_NT: return "NT";
    case ARM_NN: return "NN";
    case ARM_COUNT: break;
    }
    return "UNKNOWN";
}

__asm__(
".text\n"
".option push\n"
".option norvc\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global bht_self_entry\n"
"bht_self_entry:\n"
".global bht_self_source\n"
"bht_self_source:\n"
"bne a1, zero, bht_self_taken_target\n"
".global bht_self_fallthrough\n"
"bht_self_fallthrough:\n"
"addi a0, a0, 3\n"
"ret\n"
".global bht_self_taken_target\n"
"bht_self_taken_target:\n"
"addi a0, a0, 7\n"
"ret\n"
".option pop\n"
);

extern uint64_t bht_self_entry(uint64_t x, uint64_t flag);
extern uint64_t bht_self_source(uint64_t x, uint64_t flag);
extern uint64_t bht_self_fallthrough(uint64_t x, uint64_t flag);
extern uint64_t bht_self_taken_target(uint64_t x, uint64_t flag);

static uint64_t run_victim_window(const struct timer_ctx *timer,
                                  enum arm_kind arm,
                                  int train_reps,
                                  struct nb_perf_counter *misp_ctr,
                                  struct nb_perf_counter *br_ctr,
                                  uint64_t *misp,
                                  uint64_t *br)
{
    uint64_t x = 1;
    uint64_t t0, t1;
    uint64_t train_flag = 0;
    uint64_t victim_flag = 1;
    int do_train = 1;
    int i;

    switch (arm) {
    case ARM_NEG_T:
        do_train = 0;
        victim_flag = 1;
        break;
    case ARM_TT:
        do_train = 1;
        train_flag = 1;
        victim_flag = 1;
        break;
    case ARM_TN:
        do_train = 1;
        train_flag = 1;
        victim_flag = 0;
        break;
    case ARM_NT:
        do_train = 1;
        train_flag = 0;
        victim_flag = 1;
        break;
    case ARM_NN:
        do_train = 1;
        train_flag = 0;
        victim_flag = 0;
        break;
    case ARM_COUNT:
        break;
    }

    if (do_train) {
        for (i = 0; i < train_reps; i++)
            x = bht_self_entry(x, train_flag);
        g_sink ^= x;
    }

    nb_perf_counter_reset_enable(misp_ctr);
    nb_perf_counter_reset_enable(br_ctr);
    nb_full_fence();
    t0 = timer_read(timer);
    x = bht_self_entry(x, victim_flag);
    nb_full_fence();
    t1 = timer_read(timer);
    g_sink ^= x;
    *misp = nb_perf_counter_disable_read(misp_ctr);
    *br = nb_perf_counter_disable_read(br_ctr);
    return t1 - t0;
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    int samples = 20, warmup = 4, train_reps = 4096, rounds = 256;
    struct nb_perf_counter misp_ctr, br_ctr;
    uint64_t cycle_mean[ARM_COUNT] = {0};
    uint64_t misp_mean[ARM_COUNT] = {0};
    uint64_t br_mean[ARM_COUNT] = {0};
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
    if (nb_perf_counter_open(&misp_ctr, 0x06, "INST_BRANCH_MISPREDICT") < 0) {
        fprintf(stderr, "failed to open raw 0x06\n");
        return 1;
    }
    if (nb_perf_counter_open(&br_ctr, 0x07, "INST_BRANCH") < 0) {
        fprintf(stderr, "failed to open raw 0x07\n");
        nb_perf_counter_close(&misp_ctr);
        return 1;
    }

    for (i = 0; i < warmup; i++) {
        for (a = 0; a < ARM_COUNT; a++) {
            uint64_t m = 0, b = 0;
            (void)run_victim_window(&timer, (enum arm_kind)a, train_reps, &misp_ctr, &br_ctr, &m, &b);
        }
    }
    for (i = 0; i < samples; i++) {
        for (a = 0; a < ARM_COUNT; a++) {
            uint64_t cyc_sum = 0, misp_sum = 0, br_sum = 0;
            int r;
            for (r = 0; r < rounds; r++) {
                uint64_t m = 0, b = 0;
                cyc_sum += run_victim_window(&timer, (enum arm_kind)a, train_reps, &misp_ctr, &br_ctr, &m, &b);
                misp_sum += m;
                br_sum += b;
            }
            cycle_mean[a] += cyc_sum / (uint64_t)rounds;
            misp_mean[a] += misp_sum / (uint64_t)rounds;
            br_mean[a] += br_sum / (uint64_t)rounds;
        }
    }
    for (a = 0; a < ARM_COUNT; a++) {
        cycle_mean[a] /= (uint64_t)samples;
        misp_mean[a] /= (uint64_t)samples;
        br_mean[a] /= (uint64_t)samples;
    }

    printf("title\tBHT self baseline\n");
    printf("note\tSame conditional source B; training and victim differ only by branch outcome.\n");
    nb_print_addr_btb("source(B)", bht_self_source);
    nb_print_addr_short("fallthrough(F)", bht_self_fallthrough);
    nb_print_addr_short("taken_target(T)", bht_self_taken_target);
    printf("timer_backend\t%s\n", timer.name);
    printf("perf_primary\tINST_BRANCH_MISPREDICT(raw=0x06)\n");
    printf("perf_aux\tINST_BRANCH(raw=0x07)\n");
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n\n", rounds);
    printf("stage\texperiment\tarm\tavg_cycles\tavg_mispredict\tavg_branch\n");
    for (a = 0; a < ARM_COUNT; a++)
        printf("BHTB\tbht_self\t%s\t%llu\t%llu\t%llu\n",
               arm_name((enum arm_kind)a),
               (unsigned long long)cycle_mean[a],
               (unsigned long long)misp_mean[a],
               (unsigned long long)br_mean[a]);
    printf("BHTB\tbht_self\tDIFF_TN_TT\t%lld\t%lld\t0\n",
           (long long)(cycle_mean[ARM_TN] - cycle_mean[ARM_TT]),
           (long long)(misp_mean[ARM_TN] - misp_mean[ARM_TT]));
    printf("BHTB\tbht_self\tDIFF_NT_NN\t%lld\t%lld\t0\n",
           (long long)(cycle_mean[ARM_NT] - cycle_mean[ARM_NN]),
           (long long)(misp_mean[ARM_NT] - misp_mean[ARM_NN]));
    printf("g_sink\t%llu\n", (unsigned long long)g_sink);

    timer_close(&timer);
    nb_perf_counter_close(&br_ctr);
    nb_perf_counter_close(&misp_ctr);
    return 0;
}

#else
int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}
#endif
