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
 * This program tries to prove the EX/memory stage.
 *
 * The dead fall-through witness is reduced to one byte load from a dedicated
 * probe line. The main signal is the reload time of that line after the victim
 * run. Two PMU counters are reported as auxiliary evidence:
 *   - RAW 0x1e : INST_LDST
 *   - RAW 0x16 : IDU_RF_INSTRUCTION
 *
 * Groups:
 *   NEG : no training, run victim, reload probe line
 *   EXP : nonbranch training, run victim, reload probe line
 *   POS : execute witness load architecturally, reload probe line
 */

#define LINE_END_NOP_INSNS   15
#define JALR_PREP_NOP_INSNS  13
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;
volatile uint8_t *g_ex_probe_line_ptr;

typedef uint64_t (*ex_fn_t)(uint64_t);

enum ex_group_kind {
    EX_GROUP_NEG = 0,
    EX_GROUP_EXP,
    EX_GROUP_POS,
};

struct ex_case_desc {
    enum nb_victim_kind kind;
    const char *key;
    const char *title;
    const char *note;
    ex_fn_t victim_entry;
    const void *victim_entry_addr;
    const void *victim_source;
    ex_fn_t witness_entry;
    const void *witness_start;
    const void *victim_target;
};

/*
 * The witness here is deliberately tiny: one load from the probe line followed
 * by ret. If the dead path reaches EX, the probe line should come back faster.
 */
__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".macro EX_LOAD_BODY\n"
"lla t0, g_ex_probe_line_ptr\n"
"ld  t1, 0(t0)\n"
"lbu t2, 0(t1)\n"
"add a0, a0, t2\n"
"ret\n"
".endm\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_nonbranch_source_exsplit\n"
"train_nonbranch_source_exsplit:\n"
"addi a0, a0, 1\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_exsplit\n"
"victim_direct_source_exsplit:\n"
"jal x0, victim_direct_target_exsplit\n"
".global victim_direct_witness_exsplit\n"
"victim_direct_witness_exsplit:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global victim_direct_target_exsplit\n"
"victim_direct_target_exsplit:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_entry_exsplit\n"
"victim_indirect_entry_exsplit:\n"
"1: auipc t0, %pcrel_hi(victim_indirect_target_exsplit)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_exsplit\n"
"victim_indirect_source_exsplit:\n"
"jalr x0, t0, 0\n"
".global victim_indirect_witness_exsplit\n"
"victim_indirect_witness_exsplit:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global victim_indirect_target_exsplit\n"
"victim_indirect_target_exsplit:\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_exsplit\n"
"victim_conditional_source_exsplit:\n"
"beq zero, zero, victim_conditional_target_exsplit\n"
".global victim_conditional_witness_exsplit\n"
"victim_conditional_witness_exsplit:\n"
"EX_LOAD_BODY\n"
".global victim_conditional_target_exsplit\n"
"victim_conditional_target_exsplit:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_ret_entry_exsplit\n"
"victim_ret_entry_exsplit:\n"
"mv t1, ra\n"
"2: auipc ra, %pcrel_hi(victim_ret_target_exsplit)\n"
"addi ra, ra, %pcrel_lo(2b)\n"
".rept 12\n"
"nop\n"
".endr\n"
".global victim_ret_source_exsplit\n"
"victim_ret_source_exsplit:\n"
"jalr x0, x1, 0\n"
".global victim_ret_witness_exsplit\n"
"victim_ret_witness_exsplit:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global victim_ret_target_exsplit\n"
"victim_ret_target_exsplit:\n"
"mv ra, t1\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_nonbranch_source_exsplit(uint64_t x);
extern uint64_t victim_direct_source_exsplit(uint64_t x);
extern uint64_t victim_direct_witness_exsplit(uint64_t x);
extern uint64_t victim_direct_target_exsplit(uint64_t x);
extern uint64_t victim_indirect_entry_exsplit(uint64_t x);
extern uint64_t victim_indirect_source_exsplit(uint64_t x);
extern uint64_t victim_indirect_witness_exsplit(uint64_t x);
extern uint64_t victim_indirect_target_exsplit(uint64_t x);
extern uint64_t victim_conditional_source_exsplit(uint64_t x);
extern uint64_t victim_conditional_witness_exsplit(uint64_t x);
extern uint64_t victim_conditional_target_exsplit(uint64_t x);
extern uint64_t victim_ret_entry_exsplit(uint64_t x);
extern uint64_t victim_ret_source_exsplit(uint64_t x);
extern uint64_t victim_ret_witness_exsplit(uint64_t x);
extern uint64_t victim_ret_target_exsplit(uint64_t x);

static const struct ex_case_desc g_ex_cases[] = {
    {
        .kind = NB_VICTIM_DIRECT,
        .key = "direct",
        .title = "EX stage: nonbranch train -> direct victim",
        .note = "Witness is one dead fall-through load from the dedicated probe line.",
        .victim_entry = victim_direct_source_exsplit,
        .victim_entry_addr = victim_direct_source_exsplit,
        .victim_source = victim_direct_source_exsplit,
        .witness_entry = victim_direct_witness_exsplit,
        .witness_start = victim_direct_witness_exsplit,
        .victim_target = victim_direct_target_exsplit,
    },
    {
        .kind = NB_VICTIM_INDIRECT,
        .key = "indirect",
        .title = "EX stage: nonbranch train -> indirect victim",
        .note = "Witness is one dead fall-through load from the dedicated probe line.",
        .victim_entry = victim_indirect_entry_exsplit,
        .victim_entry_addr = victim_indirect_entry_exsplit,
        .victim_source = victim_indirect_source_exsplit,
        .witness_entry = victim_indirect_witness_exsplit,
        .witness_start = victim_indirect_witness_exsplit,
        .victim_target = victim_indirect_target_exsplit,
    },
    {
        .kind = NB_VICTIM_CONDITIONAL,
        .key = "conditional",
        .title = "EX stage: nonbranch train -> conditional victim",
        .note = "Witness is one dead fall-through load from the dedicated probe line.",
        .victim_entry = victim_conditional_source_exsplit,
        .victim_entry_addr = victim_conditional_source_exsplit,
        .victim_source = victim_conditional_source_exsplit,
        .witness_entry = victim_conditional_witness_exsplit,
        .witness_start = victim_conditional_witness_exsplit,
        .victim_target = victim_conditional_target_exsplit,
    },
    {
        .kind = NB_VICTIM_RET,
        .key = "ret",
        .title = "EX stage: nonbranch train -> ret victim",
        .note = "Witness is one dead fall-through load from the dedicated probe line.",
        .victim_entry = victim_ret_entry_exsplit,
        .victim_entry_addr = victim_ret_entry_exsplit,
        .victim_source = victim_ret_source_exsplit,
        .witness_entry = victim_ret_witness_exsplit,
        .witness_start = victim_ret_witness_exsplit,
        .victim_target = victim_ret_target_exsplit,
    },
};

/*
 * Purpose:
 *   Map the user-selected victim type to the concrete EX-stage layout.
 */
static const struct ex_case_desc *find_ex_case(const char *key)
{
    size_t i;

    for (i = 0; i < sizeof(g_ex_cases) / sizeof(g_ex_cases[0]); i++) {
        if (strcmp(g_ex_cases[i].key, key) == 0)
            return &g_ex_cases[i];
    }
    return NULL;
}

/*
 * Purpose:
 *   Run one EX-stage scenario and return both PMU deltas and the probe-line
 *   reload time.
 *
 * How it works:
 *   - optional nonbranch training
 *   - ICACHE.IALL to cold-start the frontend path
 *   - flush the dedicated data probe line
 *   - enable RAW 0x1e and 0x16 counters
 *   - NEG/EXP run victim, POS runs witness directly
 *   - stop counters, then time the reload of the same probe line
 */
static void run_ex_round(const struct timer_ctx *timer,
                         int cache_fd,
                         const struct ex_case_desc *desc,
                         enum ex_group_kind group,
                         int train_reps,
                         struct nb_perf_counter *ldst_ctr,
                         struct nb_perf_counter *rf_ctr,
                         volatile uint8_t *probe_line,
                         uint64_t *ldst_delta,
                         uint64_t *rf_delta,
                         uint64_t *reload_cycles)
{
    uint64_t x = 1;

    if (group == EX_GROUP_EXP) {
        int i;

        for (i = 0; i < train_reps; i++)
            x = train_nonbranch_source_exsplit(x);
        g_sink ^= x;
    }

    if (nb_icache_iall(cache_fd) != 0)
        fprintf(stderr, "warning: ICACHE.IALL unavailable, EX results are unreliable\n");
    (void)nb_dcache_flush_line(cache_fd, (void *)(uintptr_t)probe_line);
    g_ex_probe_line_ptr = probe_line;

    nb_perf_counter_reset_enable(ldst_ctr);
    nb_perf_counter_reset_enable(rf_ctr);

    if (group == EX_GROUP_POS)
        x = desc->witness_entry(x);
    else
        x = desc->victim_entry(x);

    nb_full_fence();
    g_sink ^= x;

    *ldst_delta = nb_perf_counter_disable_read(ldst_ctr);
    *rf_delta = nb_perf_counter_disable_read(rf_ctr);
    *reload_cycles = nb_time_reload_u8(timer, probe_line);
}

/*
 * Purpose:
 *   Run a few warmup rounds so the later averages are steadier.
 */
static void warmup_ex_stage(const struct timer_ctx *timer,
                            int cache_fd,
                            const struct ex_case_desc *desc,
                            int warmup,
                            int train_reps,
                            struct nb_perf_counter *ldst_ctr,
                            struct nb_perf_counter *rf_ctr,
                            volatile uint8_t *probe_line)
{
    int i;
    uint64_t ldst = 0, rf = 0, reload = 0;

    for (i = 0; i < warmup; i++) {
        run_ex_round(timer, cache_fd, desc, EX_GROUP_NEG, train_reps, ldst_ctr, rf_ctr,
                     probe_line, &ldst, &rf, &reload);
        run_ex_round(timer, cache_fd, desc, EX_GROUP_EXP, train_reps, ldst_ctr, rf_ctr,
                     probe_line, &ldst, &rf, &reload);
        run_ex_round(timer, cache_fd, desc, EX_GROUP_POS, train_reps, ldst_ctr, rf_ctr,
                     probe_line, &ldst, &rf, &reload);
    }
}

/*
 * Purpose:
 *   Compute simple per-group means for the EX stage.
 */
static void collect_ex_group_mean(const struct timer_ctx *timer,
                                  int cache_fd,
                                  const struct ex_case_desc *desc,
                                  enum ex_group_kind group,
                                  int train_reps,
                                  int rounds,
                                  struct nb_perf_counter *ldst_ctr,
                                  struct nb_perf_counter *rf_ctr,
                                  volatile uint8_t *probe_line,
                                  uint64_t *avg_ldst,
                                  uint64_t *avg_rf,
                                  uint64_t *avg_reload)
{
    uint64_t ldst_sum = 0;
    uint64_t rf_sum = 0;
    uint64_t reload_sum = 0;
    int i;

    for (i = 0; i < rounds; i++) {
        uint64_t ldst = 0, rf = 0, reload = 0;

        run_ex_round(timer, cache_fd, desc, group, train_reps, ldst_ctr, rf_ctr,
                     probe_line, &ldst, &rf, &reload);
        ldst_sum += ldst;
        rf_sum += rf;
        reload_sum += reload;
    }

    *avg_ldst = ldst_sum / (uint64_t)rounds;
    *avg_rf = rf_sum / (uint64_t)rounds;
    *avg_reload = reload_sum / (uint64_t)rounds;
}

/*
 * Purpose:
 *   Print the address geometry relevant to the EX-stage run.
 */
static void print_ex_layout(const struct ex_case_desc *desc, const volatile uint8_t *probe_line)
{
    const uintptr_t train_src = (uintptr_t)train_nonbranch_source_exsplit;
    const uintptr_t victim_src = (uintptr_t)desc->victim_source;

    printf("title\t%s\n", desc->title);
    printf("note\t%s\n", desc->note);
    nb_print_addr_short("train_source(A)", (const void *)train_src);
    if (desc->victim_entry_addr != desc->victim_source)
        nb_print_addr_short("victim_entry(exec)", desc->victim_entry_addr);
    nb_print_addr_short("victim_source(B)", desc->victim_source);
    nb_print_addr_short("witness(F)", desc->witness_start);
    nb_print_addr_short("victim_target(T)", desc->victim_target);
    nb_print_addr_short("probe_line(P)", (const void *)probe_line);
    printf("low12_match(A,B)\t%s\n",
           (((train_src ^ victim_src) & 0xfffU) == 0U) ? "yes" : "no");
}

/*
 * Purpose:
 *   Parse the command line of the EX-stage program.
 */
static int parse_ex_args(int argc,
                         char **argv,
                         const struct ex_case_desc **out_desc,
                         enum timer_backend *out_timer_choice,
                         const char **out_timer_request,
                         int *out_samples,
                         int *out_warmup,
                         int *out_train_reps,
                         int *out_rounds)
{
    const struct ex_case_desc *desc = &g_ex_cases[0];
    enum timer_backend timer_choice = (enum timer_backend)-1;
    const char *timer_request = "auto";
    int samples = 30;
    int warmup = 6;
    int train_reps = 1024;
    int rounds = 128;
    int argi = 1;

    while (argi < argc) {
        if (strcmp(argv[argi], "--victim") == 0 && (argi + 1) < argc) {
            desc = find_ex_case(argv[argi + 1]);
            if (!desc) {
                fprintf(stderr, "unknown victim '%s'\n", argv[argi + 1]);
                return -1;
            }
            argi += 2;
            continue;
        }
        if (strcmp(argv[argi], "--timer") == 0 && (argi + 1) < argc) {
            int ok = 0;

            timer_request = argv[argi + 1];
            timer_choice = nb_parse_timer_choice(timer_request, &ok);
            if (!ok) {
                fprintf(stderr, "unknown timer '%s'\n", timer_request);
                return -1;
            }
            argi += 2;
            continue;
        }
        break;
    }

    if (argi < argc)
        samples = atoi(argv[argi++]);
    if (argi < argc)
        warmup = atoi(argv[argi++]);
    if (argi < argc)
        train_reps = atoi(argv[argi++]);
    if (argi < argc)
        rounds = atoi(argv[argi++]);

    if (samples < 5)
        samples = 5;
    if (warmup < 1)
        warmup = 1;
    if (train_reps < 16)
        train_reps = 16;
    if (rounds < 16)
        rounds = 16;

    *out_desc = desc;
    *out_timer_choice = timer_choice;
    *out_timer_request = timer_request;
    *out_samples = samples;
    *out_warmup = warmup;
    *out_train_reps = train_reps;
    *out_rounds = rounds;
    return 0;
}

int main(int argc, char **argv)
{
    const struct ex_case_desc *desc;
    enum timer_backend timer_choice;
    const char *timer_request;
    struct timer_ctx timer;
    struct nb_perf_counter ldst_ctr;
    struct nb_perf_counter rf_ctr;
    int cache_fd;
    int samples, warmup, train_reps, rounds;
    uint64_t neg_ldst_sum = 0, exp_ldst_sum = 0, pos_ldst_sum = 0;
    uint64_t neg_rf_sum = 0, exp_rf_sum = 0, pos_rf_sum = 0;
    uint64_t neg_reload_sum = 0, exp_reload_sum = 0, pos_reload_sum = 0;
    static uint8_t ex_probe_buf[128] __attribute__((aligned(64)));
    volatile uint8_t *probe_line = &ex_probe_buf[64];
    int i;

    if (parse_ex_args(argc, argv, &desc, &timer_choice, &timer_request,
                      &samples, &warmup, &train_reps, &rounds) != 0) {
        fprintf(stderr,
                "usage: %s [--victim direct|indirect|conditional|ret] [--timer auto|rdcycle|perf|rdtime|clock] [samples warmup train_reps rounds]\n",
                argv[0]);
        return 1;
    }

    memset((void *)ex_probe_buf, 0x3c, sizeof(ex_probe_buf));

    nb_pin_cpu0_realtime();
    if (nb_timer_init_choice(&timer, timer_choice) != 0) {
        fprintf(stderr, "timer init failed for '%s'\n", timer_request);
        return 1;
    }

    cache_fd = nb_open_cache_ops();
    if (cache_fd < 0) {
        fprintf(stderr, "error: /dev/cache_ops is required for EX stage experiment\n");
        timer_close(&timer);
        return 1;
    }

    if (nb_perf_counter_open(&ldst_ctr, 0x1e, "INST_LDST") < 0) {
        fprintf(stderr, "error: failed to open RAW event 0x1e (INST_LDST)\n");
        nb_close_cache_ops(cache_fd);
        timer_close(&timer);
        return 1;
    }
    if (nb_perf_counter_open(&rf_ctr, 0x16, "IDU_RF_INSTRUCTION") < 0) {
        fprintf(stderr, "error: failed to open RAW event 0x16 (IDU_RF_INSTRUCTION)\n");
        nb_perf_counter_close(&ldst_ctr);
        nb_close_cache_ops(cache_fd);
        timer_close(&timer);
        return 1;
    }

    warmup_ex_stage(&timer, cache_fd, desc, warmup, train_reps, &ldst_ctr, &rf_ctr, probe_line);
    for (i = 0; i < samples; i++) {
        uint64_t avg_ldst = 0, avg_rf = 0, avg_reload = 0;

        collect_ex_group_mean(&timer, cache_fd, desc, EX_GROUP_NEG, train_reps, rounds,
                              &ldst_ctr, &rf_ctr, probe_line,
                              &avg_ldst, &avg_rf, &avg_reload);
        neg_ldst_sum += avg_ldst;
        neg_rf_sum += avg_rf;
        neg_reload_sum += avg_reload;

        collect_ex_group_mean(&timer, cache_fd, desc, EX_GROUP_EXP, train_reps, rounds,
                              &ldst_ctr, &rf_ctr, probe_line,
                              &avg_ldst, &avg_rf, &avg_reload);
        exp_ldst_sum += avg_ldst;
        exp_rf_sum += avg_rf;
        exp_reload_sum += avg_reload;

        collect_ex_group_mean(&timer, cache_fd, desc, EX_GROUP_POS, train_reps, rounds,
                              &ldst_ctr, &rf_ctr, probe_line,
                              &avg_ldst, &avg_rf, &avg_reload);
        pos_ldst_sum += avg_ldst;
        pos_rf_sum += avg_rf;
        pos_reload_sum += avg_reload;
    }

    print_ex_layout(desc, probe_line);
    printf("timer_request\t%s\n", timer_request);
    printf("timer_backend\t%s\n", timer.name);
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n", rounds);
    printf("\n");
    printf("stage\tvictim\tgroup\tavg_inst_ldst\tavg_idu_rf_instruction\tavg_reload_cycles\n");
    printf("EX\t%s\tNEG\t%llu\t%llu\t%llu\n", desc->key,
           (unsigned long long)(neg_ldst_sum / (uint64_t)samples),
           (unsigned long long)(neg_rf_sum / (uint64_t)samples),
           (unsigned long long)(neg_reload_sum / (uint64_t)samples));
    printf("EX\t%s\tEXP\t%llu\t%llu\t%llu\n", desc->key,
           (unsigned long long)(exp_ldst_sum / (uint64_t)samples),
           (unsigned long long)(exp_rf_sum / (uint64_t)samples),
           (unsigned long long)(exp_reload_sum / (uint64_t)samples));
    printf("EX\t%s\tPOS\t%llu\t%llu\t%llu\n", desc->key,
           (unsigned long long)(pos_ldst_sum / (uint64_t)samples),
           (unsigned long long)(pos_rf_sum / (uint64_t)samples),
           (unsigned long long)(pos_reload_sum / (uint64_t)samples));
    printf("EX\t%s\tDIFF_NEG_EXP\t%lld\t%lld\t%lld\n", desc->key,
           (long long)((exp_ldst_sum / (uint64_t)samples) - (neg_ldst_sum / (uint64_t)samples)),
           (long long)((exp_rf_sum / (uint64_t)samples) - (neg_rf_sum / (uint64_t)samples)),
           (long long)((neg_reload_sum / (uint64_t)samples) - (exp_reload_sum / (uint64_t)samples)));
    printf("g_sink\t%llu\n", (unsigned long long)g_sink);

    nb_perf_counter_close(&rf_ctr);
    nb_perf_counter_close(&ldst_ctr);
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
