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
 * This is the alias-aware EX/memory redesign.
 *
 * We keep the same BTB-source layout as the IF/ID alias-aware programs:
 *   CONTROL : different row9 and different idx10
 *   ROW9    : same row9 only
 *   EXACT   : same full idx10
 *
 * The witness is a single load from a dedicated probe line. The main signal is
 * the later reload time of that same line.
 *
 * Reported metrics:
 *   - reload_cycles : primary EX-side signal (lower means the line was loaded)
 *   - RAW 0x1e      : INST_LDST (auxiliary)
 *   - RAW 0x16      : IDU_RF_INSTRUCTION (auxiliary)
 *
 * Rationale:
 *   POS must produce a clearly faster reload than NEG, otherwise the EX-side
 *   channel is not working. If EXACT is faster than CONTROL/ROW9 on reload,
 *   that suggests the dead witness load reached EX more often under exact BTB
 *   source aliasing.
 */

#define LINE_END_NOP_INSNS           15
#define JALR_PREP_NOP_INSNS          13
#define RET_PREP_NOP_INSNS           12
#define PAD_EXACT_TO_CONTROL_NOPINS  495
#define PAD_CONTROL_TO_ROW9_NOPINS   495
#define PAD_ROW9_TO_VICTIM_NOPINS    1007
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;
volatile uint8_t *g_ex_probe_line_ptr;

typedef uint64_t (*ex_fn_t)(uint64_t);

enum ex_group_kind {
    EX_GROUP_NEG = 0,
    EX_GROUP_CONTROL,
    EX_GROUP_ROW9,
    EX_GROUP_EXACT,
    EX_GROUP_POS,
    EX_GROUP_COUNT,
};

struct ex_case_desc {
    enum nb_victim_kind kind;
    const char *key;
    const char *title;
    const char *note;
    ex_fn_t train_control;
    const void *train_control_src;
    ex_fn_t train_row9;
    const void *train_row9_src;
    ex_fn_t train_exact;
    const void *train_exact_src;
    ex_fn_t victim_entry;
    const void *victim_entry_addr;
    const void *victim_source;
    ex_fn_t witness_entry;
    const void *witness_start;
    const void *victim_target;
};

__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".macro EX_LOAD_BODY inc\n"
"lla t0, g_ex_probe_line_ptr\n"
"ld  t1, 0(t0)\n"
"lbu t2, 0(t1)\n"
"add a0, a0, t2\n"
"addi a0, a0, \\inc\n"
"ret\n"
".endm\n"
"\n"
".p2align 13\n"
"ex_direct_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_exact_ex_alias\n"
"train_direct_exact_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_control_ex_alias\n"
"train_direct_control_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_row9_ex_alias\n"
"train_direct_row9_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_ex_alias\n"
"victim_direct_source_ex_alias:\n"
"jal x0, victim_direct_target_ex_alias\n"
".global victim_direct_witness_ex_alias\n"
"victim_direct_witness_ex_alias:\n"
"EX_LOAD_BODY 11\n"
".global victim_direct_target_ex_alias\n"
"victim_direct_target_ex_alias:\n"
"ret\n"
"\n"
".p2align 13\n"
"ex_indirect_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_exact_ex_alias\n"
"train_indirect_exact_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_control_ex_alias\n"
"train_indirect_control_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_row9_ex_alias\n"
"train_indirect_row9_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_entry_ex_alias\n"
"victim_indirect_entry_ex_alias:\n"
"1: auipc t0, %pcrel_hi(victim_indirect_target_ex_alias)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_ex_alias\n"
"victim_indirect_source_ex_alias:\n"
"jalr x0, t0, 0\n"
".global victim_indirect_witness_ex_alias\n"
"victim_indirect_witness_ex_alias:\n"
"EX_LOAD_BODY 23\n"
".global victim_indirect_target_ex_alias\n"
"victim_indirect_target_ex_alias:\n"
"ret\n"
"\n"
".p2align 13\n"
"ex_conditional_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_exact_ex_alias\n"
"train_conditional_exact_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_control_ex_alias\n"
"train_conditional_control_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_row9_ex_alias\n"
"train_conditional_row9_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_ex_alias\n"
"victim_conditional_source_ex_alias:\n"
"beq zero, zero, victim_conditional_target_ex_alias\n"
".global victim_conditional_witness_ex_alias\n"
"victim_conditional_witness_ex_alias:\n"
"EX_LOAD_BODY 41\n"
".global victim_conditional_target_ex_alias\n"
"victim_conditional_target_ex_alias:\n"
"ret\n"
"\n"
".p2align 13\n"
"ex_ret_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_exact_ex_alias\n"
"train_ret_exact_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_control_ex_alias\n"
"train_ret_control_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_row9_ex_alias\n"
"train_ret_row9_ex_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".global victim_ret_entry_ex_alias\n"
"victim_ret_entry_ex_alias:\n"
"mv t1, ra\n"
"2: auipc ra, %pcrel_hi(victim_ret_target_ex_alias)\n"
"addi ra, ra, %pcrel_lo(2b)\n"
".rept " STR(RET_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ret_source_ex_alias\n"
"victim_ret_source_ex_alias:\n"
"jalr x0, x1, 0\n"
".global victim_ret_witness_ex_alias\n"
"victim_ret_witness_ex_alias:\n"
"EX_LOAD_BODY 59\n"
".global victim_ret_target_ex_alias\n"
"victim_ret_target_ex_alias:\n"
"mv ra, t1\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_direct_control_ex_alias(uint64_t x);
extern uint64_t train_direct_row9_ex_alias(uint64_t x);
extern uint64_t train_direct_exact_ex_alias(uint64_t x);
extern uint64_t victim_direct_source_ex_alias(uint64_t x);
extern uint64_t victim_direct_witness_ex_alias(uint64_t x);
extern uint64_t victim_direct_target_ex_alias(uint64_t x);

extern uint64_t train_indirect_control_ex_alias(uint64_t x);
extern uint64_t train_indirect_row9_ex_alias(uint64_t x);
extern uint64_t train_indirect_exact_ex_alias(uint64_t x);
extern uint64_t victim_indirect_entry_ex_alias(uint64_t x);
extern uint64_t victim_indirect_source_ex_alias(uint64_t x);
extern uint64_t victim_indirect_witness_ex_alias(uint64_t x);
extern uint64_t victim_indirect_target_ex_alias(uint64_t x);

extern uint64_t train_conditional_control_ex_alias(uint64_t x);
extern uint64_t train_conditional_row9_ex_alias(uint64_t x);
extern uint64_t train_conditional_exact_ex_alias(uint64_t x);
extern uint64_t victim_conditional_source_ex_alias(uint64_t x);
extern uint64_t victim_conditional_witness_ex_alias(uint64_t x);
extern uint64_t victim_conditional_target_ex_alias(uint64_t x);

extern uint64_t train_ret_control_ex_alias(uint64_t x);
extern uint64_t train_ret_row9_ex_alias(uint64_t x);
extern uint64_t train_ret_exact_ex_alias(uint64_t x);
extern uint64_t victim_ret_entry_ex_alias(uint64_t x);
extern uint64_t victim_ret_source_ex_alias(uint64_t x);
extern uint64_t victim_ret_witness_ex_alias(uint64_t x);
extern uint64_t victim_ret_target_ex_alias(uint64_t x);

static const struct ex_case_desc g_ex_cases[] = {
    {
        .kind = NB_VICTIM_DIRECT,
        .key = "direct",
        .title = "EX stage (alias-aware): nonbranch train -> direct victim",
        .note = "Primary metric is reload time of the dedicated witness probe line.",
        .train_control = train_direct_control_ex_alias,
        .train_control_src = train_direct_control_ex_alias,
        .train_row9 = train_direct_row9_ex_alias,
        .train_row9_src = train_direct_row9_ex_alias,
        .train_exact = train_direct_exact_ex_alias,
        .train_exact_src = train_direct_exact_ex_alias,
        .victim_entry = victim_direct_source_ex_alias,
        .victim_entry_addr = victim_direct_source_ex_alias,
        .victim_source = victim_direct_source_ex_alias,
        .witness_entry = victim_direct_witness_ex_alias,
        .witness_start = victim_direct_witness_ex_alias,
        .victim_target = victim_direct_target_ex_alias,
    },
    {
        .kind = NB_VICTIM_INDIRECT,
        .key = "indirect",
        .title = "EX stage (alias-aware): nonbranch train -> indirect victim",
        .note = "Primary metric is reload time of the dedicated witness probe line.",
        .train_control = train_indirect_control_ex_alias,
        .train_control_src = train_indirect_control_ex_alias,
        .train_row9 = train_indirect_row9_ex_alias,
        .train_row9_src = train_indirect_row9_ex_alias,
        .train_exact = train_indirect_exact_ex_alias,
        .train_exact_src = train_indirect_exact_ex_alias,
        .victim_entry = victim_indirect_entry_ex_alias,
        .victim_entry_addr = victim_indirect_entry_ex_alias,
        .victim_source = victim_indirect_source_ex_alias,
        .witness_entry = victim_indirect_witness_ex_alias,
        .witness_start = victim_indirect_witness_ex_alias,
        .victim_target = victim_indirect_target_ex_alias,
    },
    {
        .kind = NB_VICTIM_CONDITIONAL,
        .key = "conditional",
        .title = "EX stage (alias-aware): nonbranch train -> conditional victim",
        .note = "Primary metric is reload time of the dedicated witness probe line.",
        .train_control = train_conditional_control_ex_alias,
        .train_control_src = train_conditional_control_ex_alias,
        .train_row9 = train_conditional_row9_ex_alias,
        .train_row9_src = train_conditional_row9_ex_alias,
        .train_exact = train_conditional_exact_ex_alias,
        .train_exact_src = train_conditional_exact_ex_alias,
        .victim_entry = victim_conditional_source_ex_alias,
        .victim_entry_addr = victim_conditional_source_ex_alias,
        .victim_source = victim_conditional_source_ex_alias,
        .witness_entry = victim_conditional_witness_ex_alias,
        .witness_start = victim_conditional_witness_ex_alias,
        .victim_target = victim_conditional_target_ex_alias,
    },
    {
        .kind = NB_VICTIM_RET,
        .key = "ret",
        .title = "EX stage (alias-aware): nonbranch train -> ret victim",
        .note = "Primary metric is reload time of the dedicated witness probe line.",
        .train_control = train_ret_control_ex_alias,
        .train_control_src = train_ret_control_ex_alias,
        .train_row9 = train_ret_row9_ex_alias,
        .train_row9_src = train_ret_row9_ex_alias,
        .train_exact = train_ret_exact_ex_alias,
        .train_exact_src = train_ret_exact_ex_alias,
        .victim_entry = victim_ret_entry_ex_alias,
        .victim_entry_addr = victim_ret_entry_ex_alias,
        .victim_source = victim_ret_source_ex_alias,
        .witness_entry = victim_ret_witness_ex_alias,
        .witness_start = victim_ret_witness_ex_alias,
        .victim_target = victim_ret_target_ex_alias,
    },
};

static const char *ex_group_name(enum ex_group_kind group)
{
    switch (group) {
    case EX_GROUP_NEG: return "NEG";
    case EX_GROUP_CONTROL: return "CONTROL";
    case EX_GROUP_ROW9: return "ROW9";
    case EX_GROUP_EXACT: return "EXACT";
    case EX_GROUP_POS: return "POS";
    case EX_GROUP_COUNT: break;
    }
    return "UNKNOWN";
}

static const struct ex_case_desc *find_ex_case(const char *key)
{
    size_t i;

    for (i = 0; i < sizeof(g_ex_cases) / sizeof(g_ex_cases[0]); i++) {
        if (strcmp(g_ex_cases[i].key, key) == 0)
            return &g_ex_cases[i];
    }
    return NULL;
}

static ex_fn_t select_train_fn(const struct ex_case_desc *desc, enum ex_group_kind group)
{
    switch (group) {
    case EX_GROUP_CONTROL: return desc->train_control;
    case EX_GROUP_ROW9: return desc->train_row9;
    case EX_GROUP_EXACT: return desc->train_exact;
    case EX_GROUP_NEG:
    case EX_GROUP_POS:
    case EX_GROUP_COUNT:
    default:
        return NULL;
    }
}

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
    ex_fn_t train_fn = select_train_fn(desc, group);

    if (train_fn) {
        int i;
        for (i = 0; i < train_reps; i++)
            x = train_fn(x);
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
        int g;
        for (g = 0; g < EX_GROUP_COUNT; g++)
            run_ex_round(timer, cache_fd, desc, (enum ex_group_kind)g, train_reps,
                         ldst_ctr, rf_ctr, probe_line, &ldst, &rf, &reload);
    }
}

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
        uint64_t ldst = 0;
        uint64_t rf = 0;
        uint64_t reload = 0;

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

static void print_ex_layout(const struct ex_case_desc *desc, const volatile uint8_t *probe_line)
{
    const uintptr_t victim_src = (uintptr_t)desc->victim_source;

    printf("title\t%s\n", desc->title);
    printf("note\t%s\n", desc->note);
    nb_print_addr_btb("train_control", desc->train_control_src);
    nb_print_addr_btb("train_row9", desc->train_row9_src);
    nb_print_addr_btb("train_exact", desc->train_exact_src);
    if (desc->victim_entry_addr != desc->victim_source)
        nb_print_addr_short("victim_entry(exec)", desc->victim_entry_addr);
    nb_print_addr_btb("victim_source(B)", desc->victim_source);
    nb_print_addr_short("witness(F)", desc->witness_start);
    nb_print_addr_short("victim_target(T)", desc->victim_target);
    nb_print_addr_short("probe_line", (const void *)probe_line);
    printf("delta_control_to_victim\t%lld\n",
           (long long)(victim_src - (uintptr_t)desc->train_control_src));
    printf("delta_row9_to_victim\t%lld\n",
           (long long)(victim_src - (uintptr_t)desc->train_row9_src));
    printf("delta_exact_to_victim\t%lld\n",
           (long long)(victim_src - (uintptr_t)desc->train_exact_src));
}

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
    int samples = 20;
    int warmup = 4;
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

    if (samples < 5) samples = 5;
    if (warmup < 1) warmup = 1;
    if (train_reps < 16) train_reps = 16;
    if (rounds < 8) rounds = 8;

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
    int samples, warmup, train_reps, rounds;
    int cache_fd;
    struct nb_perf_counter ldst_ctr;
    struct nb_perf_counter rf_ctr;
    uint64_t ldst_means[EX_GROUP_COUNT] = {0};
    uint64_t rf_means[EX_GROUP_COUNT] = {0};
    uint64_t reload_means[EX_GROUP_COUNT] = {0};
    uint8_t *probe_alloc = NULL;
    volatile uint8_t *probe_line;
    int i, g;

    if (parse_ex_args(argc, argv, &desc, &timer_choice, &timer_request,
                      &samples, &warmup, &train_reps, &rounds) != 0) {
        fprintf(stderr,
                "usage: %s [--victim direct|indirect|conditional|ret] [--timer auto|rdcycle|perf|rdtime|clock] [samples warmup train_reps rounds]\n",
                argv[0]);
        return 1;
    }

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

    if (posix_memalign((void **)&probe_alloc, 64, 256) != 0 || !probe_alloc) {
        fprintf(stderr, "error: failed to allocate probe line\n");
        nb_close_cache_ops(cache_fd);
        timer_close(&timer);
        return 1;
    }
    memset(probe_alloc, 0x5a, 256);
    probe_line = probe_alloc;

    if (nb_perf_counter_open(&ldst_ctr, 0x1e, "INST_LDST") < 0) {
        fprintf(stderr, "error: failed to open RAW 0x1e INST_LDST counter\n");
        free(probe_alloc);
        nb_close_cache_ops(cache_fd);
        timer_close(&timer);
        return 1;
    }
    if (nb_perf_counter_open(&rf_ctr, 0x16, "IDU_RF_INSTRUCTION") < 0) {
        fprintf(stderr, "error: failed to open RAW 0x16 IDU_RF_INSTRUCTION counter\n");
        nb_perf_counter_close(&ldst_ctr);
        free(probe_alloc);
        nb_close_cache_ops(cache_fd);
        timer_close(&timer);
        return 1;
    }

    warmup_ex_stage(&timer, cache_fd, desc, warmup, train_reps, &ldst_ctr, &rf_ctr, probe_line);
    for (i = 0; i < samples; i++) {
        for (g = 0; g < EX_GROUP_COUNT; g++) {
            uint64_t avg_ldst = 0;
            uint64_t avg_rf = 0;
            uint64_t avg_reload = 0;
            collect_ex_group_mean(&timer, cache_fd, desc, (enum ex_group_kind)g,
                                  train_reps, rounds, &ldst_ctr, &rf_ctr, probe_line,
                                  &avg_ldst, &avg_rf, &avg_reload);
            ldst_means[g] += avg_ldst;
            rf_means[g] += avg_rf;
            reload_means[g] += avg_reload;
        }
    }
    for (g = 0; g < EX_GROUP_COUNT; g++) {
        ldst_means[g] /= (uint64_t)samples;
        rf_means[g] /= (uint64_t)samples;
        reload_means[g] /= (uint64_t)samples;
    }

    print_ex_layout(desc, probe_line);
    printf("timer_request\t%s\n", timer_request);
    printf("timer_backend\t%s\n", timer.name);
    printf("perf_primary\tINST_LDST(raw=0x1e)\n");
    printf("perf_aux\tIDU_RF_INSTRUCTION(raw=0x16)\n");
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n", rounds);
    printf("\n");
    printf("stage\tvictim\tgroup\tavg_reload_cycles\tavg_ldst\tavg_rf\n");
    for (g = 0; g < EX_GROUP_COUNT; g++) {
        printf("EX2\t%s\t%s\t%llu\t%llu\t%llu\n",
               desc->key,
               ex_group_name((enum ex_group_kind)g),
               (unsigned long long)reload_means[g],
               (unsigned long long)ldst_means[g],
               (unsigned long long)rf_means[g]);
    }
    printf("EX2\t%s\tDIFF_RELOAD_CONTROL_EXACT\t%lld\t0\t0\n",
           desc->key,
           (long long)(reload_means[EX_GROUP_CONTROL] - reload_means[EX_GROUP_EXACT]));
    printf("EX2\t%s\tDIFF_RELOAD_ROW9_EXACT\t%lld\t0\t0\n",
           desc->key,
           (long long)(reload_means[EX_GROUP_ROW9] - reload_means[EX_GROUP_EXACT]));
    printf("EX2\t%s\tDIFF_RELOAD_NEG_POS\t%lld\t0\t0\n",
           desc->key,
           (long long)(reload_means[EX_GROUP_NEG] - reload_means[EX_GROUP_POS]));
    printf("EX2\t%s\tDIFF_LDST_EXACT_CONTROL\t0\t%lld\t0\n",
           desc->key,
           (long long)(ldst_means[EX_GROUP_EXACT] - ldst_means[EX_GROUP_CONTROL]));
    printf("EX2\t%s\tDIFF_RF_EXACT_CONTROL\t0\t0\t%lld\n",
           desc->key,
           (long long)(rf_means[EX_GROUP_EXACT] - rf_means[EX_GROUP_CONTROL]));
    printf("g_sink\t%llu\n", (unsigned long long)g_sink);

    nb_perf_counter_close(&rf_ctr);
    nb_perf_counter_close(&ldst_ctr);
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
