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
 * This is the alias-aware IF redesign.
 *
 * It follows the newer BTB reverse-engineering result that observable behaviour
 * on this board matches a 10-bit source index closer to PC[12:3].
 *
 * Therefore each victim now has three nonbranch training sources:
 *   - control : different row9 and different idx10
 *   - row9    : same row9 only (same PC[11:3], different bit12)
 *   - exact   : same full idx10 (same PC[12:3])
 *
 * Together with NEG and POS, the groups are:
 *   - NEG     : no training
 *   - CONTROL : train with nonbranch source at control address
 *   - ROW9    : train with nonbranch source sharing only row9
 *   - EXACT   : train with nonbranch source sharing full idx10
 *   - POS     : architecturally execute witness once, then probe witness
 *
 * The probe signal is still I-cache timing of the dead fall-through witness.
 */

#define LINE_END_NOP_INSNS           15
#define JALR_PREP_NOP_INSNS          13
#define RET_PREP_NOP_INSNS           12
#define PAD_EXACT_TO_CONTROL_NOPINS  495
#define PAD_CONTROL_TO_ROW9_NOPINS   495
#define PAD_ROW9_TO_VICTIM_NOPINS    1007
#define IF_WITNESS_GROUPS            16
#define IF_WITNESS_BYTES             (IF_WITNESS_GROUPS * 4 * 4)
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;

typedef uint64_t (*if_fn_t)(uint64_t);

enum if_group_kind {
    IF_GROUP_NEG = 0,
    IF_GROUP_CONTROL,
    IF_GROUP_ROW9,
    IF_GROUP_EXACT,
    IF_GROUP_POS,
    IF_GROUP_COUNT,
};

struct if_case_desc {
    enum nb_victim_kind kind;
    const char *key;
    const char *title;
    const char *note;
    if_fn_t train_control;
    const void *train_control_src;
    if_fn_t train_row9;
    const void *train_row9_src;
    if_fn_t train_exact;
    const void *train_exact_src;
    if_fn_t victim_entry;
    const void *victim_entry_addr;
    const void *victim_source;
    if_fn_t witness_entry;
    const void *witness_start;
    const void *victim_target;
    size_t witness_bytes;
};

/*
 * Layout rationale
 * ----------------
 * For each victim family we build one 8 KiB-index experiment group:
 *
 *   base + 0x003c : exact nonbranch train source
 *   base + 0x083c : control nonbranch train source
 *   base + 0x103c : row9-only nonbranch train source
 *   base + 0x203c : victim source
 *   base + 0x2040 : dead fall-through witness
 *
 * Hence relative to the victim source:
 *   exact   = -0x2000  -> same PC[12:3]
 *   row9    = -0x1000  -> same PC[11:3], different bit12
 *   control = -0x1800  -> different idx10 and different row9
 */
__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".p2align 13\n"
"if_direct_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_exact_if_alias\n"
"train_direct_exact_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_control_if_alias\n"
"train_direct_control_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_row9_if_alias\n"
"train_direct_row9_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_if_alias\n"
"victim_direct_source_if_alias:\n"
"jal x0, victim_direct_target_if_alias\n"
".global victim_direct_witness_if_alias\n"
"victim_direct_witness_if_alias:\n"
".rept " STR(IF_WITNESS_GROUPS) "\n"
"addi a0, a0, 11\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
".endr\n"
"ret\n"
".global victim_direct_target_if_alias\n"
"victim_direct_target_if_alias:\n"
"ret\n"
"\n"
".p2align 13\n"
"if_indirect_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_exact_if_alias\n"
"train_indirect_exact_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_control_if_alias\n"
"train_indirect_control_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_row9_if_alias\n"
"train_indirect_row9_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_entry_if_alias\n"
"victim_indirect_entry_if_alias:\n"
"1: auipc t0, %pcrel_hi(victim_indirect_target_if_alias)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_if_alias\n"
"victim_indirect_source_if_alias:\n"
"jalr x0, t0, 0\n"
".global victim_indirect_witness_if_alias\n"
"victim_indirect_witness_if_alias:\n"
".rept " STR(IF_WITNESS_GROUPS) "\n"
"addi a0, a0, 23\n"
"addi a0, a0, 29\n"
"addi a0, a0, 31\n"
"addi a0, a0, 37\n"
".endr\n"
"ret\n"
".global victim_indirect_target_if_alias\n"
"victim_indirect_target_if_alias:\n"
"ret\n"
"\n"
".p2align 13\n"
"if_conditional_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_exact_if_alias\n"
"train_conditional_exact_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_control_if_alias\n"
"train_conditional_control_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_row9_if_alias\n"
"train_conditional_row9_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_if_alias\n"
"victim_conditional_source_if_alias:\n"
"beq zero, zero, victim_conditional_target_if_alias\n"
".global victim_conditional_witness_if_alias\n"
"victim_conditional_witness_if_alias:\n"
".rept " STR(IF_WITNESS_GROUPS) "\n"
"addi a0, a0, 41\n"
"addi a0, a0, 43\n"
"addi a0, a0, 47\n"
"addi a0, a0, 53\n"
".endr\n"
"ret\n"
".global victim_conditional_target_if_alias\n"
"victim_conditional_target_if_alias:\n"
"ret\n"
"\n"
".p2align 13\n"
"if_ret_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_exact_if_alias\n"
"train_ret_exact_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_control_if_alias\n"
"train_ret_control_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_row9_if_alias\n"
"train_ret_row9_if_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".global victim_ret_entry_if_alias\n"
"victim_ret_entry_if_alias:\n"
"mv t1, ra\n"
"2: auipc ra, %pcrel_hi(victim_ret_target_if_alias)\n"
"addi ra, ra, %pcrel_lo(2b)\n"
".rept " STR(RET_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ret_source_if_alias\n"
"victim_ret_source_if_alias:\n"
"jalr x0, x1, 0\n"
".global victim_ret_witness_if_alias\n"
"victim_ret_witness_if_alias:\n"
".rept " STR(IF_WITNESS_GROUPS) "\n"
"addi a0, a0, 59\n"
"addi a0, a0, 61\n"
"addi a0, a0, 67\n"
"addi a0, a0, 71\n"
".endr\n"
"ret\n"
".global victim_ret_target_if_alias\n"
"victim_ret_target_if_alias:\n"
"mv ra, t1\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_direct_control_if_alias(uint64_t x);
extern uint64_t train_direct_row9_if_alias(uint64_t x);
extern uint64_t train_direct_exact_if_alias(uint64_t x);
extern uint64_t victim_direct_source_if_alias(uint64_t x);
extern uint64_t victim_direct_witness_if_alias(uint64_t x);
extern uint64_t victim_direct_target_if_alias(uint64_t x);

extern uint64_t train_indirect_control_if_alias(uint64_t x);
extern uint64_t train_indirect_row9_if_alias(uint64_t x);
extern uint64_t train_indirect_exact_if_alias(uint64_t x);
extern uint64_t victim_indirect_entry_if_alias(uint64_t x);
extern uint64_t victim_indirect_source_if_alias(uint64_t x);
extern uint64_t victim_indirect_witness_if_alias(uint64_t x);
extern uint64_t victim_indirect_target_if_alias(uint64_t x);

extern uint64_t train_conditional_control_if_alias(uint64_t x);
extern uint64_t train_conditional_row9_if_alias(uint64_t x);
extern uint64_t train_conditional_exact_if_alias(uint64_t x);
extern uint64_t victim_conditional_source_if_alias(uint64_t x);
extern uint64_t victim_conditional_witness_if_alias(uint64_t x);
extern uint64_t victim_conditional_target_if_alias(uint64_t x);

extern uint64_t train_ret_control_if_alias(uint64_t x);
extern uint64_t train_ret_row9_if_alias(uint64_t x);
extern uint64_t train_ret_exact_if_alias(uint64_t x);
extern uint64_t victim_ret_entry_if_alias(uint64_t x);
extern uint64_t victim_ret_source_if_alias(uint64_t x);
extern uint64_t victim_ret_witness_if_alias(uint64_t x);
extern uint64_t victim_ret_target_if_alias(uint64_t x);

static const struct if_case_desc g_if_cases[] = {
    {
        .kind = NB_VICTIM_DIRECT,
        .key = "direct",
        .title = "IF stage (alias-aware): nonbranch train -> direct victim",
        .note = "Compare control / row9 / exact training against a direct-branch victim.",
        .train_control = train_direct_control_if_alias,
        .train_control_src = train_direct_control_if_alias,
        .train_row9 = train_direct_row9_if_alias,
        .train_row9_src = train_direct_row9_if_alias,
        .train_exact = train_direct_exact_if_alias,
        .train_exact_src = train_direct_exact_if_alias,
        .victim_entry = victim_direct_source_if_alias,
        .victim_entry_addr = victim_direct_source_if_alias,
        .victim_source = victim_direct_source_if_alias,
        .witness_entry = victim_direct_witness_if_alias,
        .witness_start = victim_direct_witness_if_alias,
        .victim_target = victim_direct_target_if_alias,
        .witness_bytes = IF_WITNESS_BYTES,
    },
    {
        .kind = NB_VICTIM_INDIRECT,
        .key = "indirect",
        .title = "IF stage (alias-aware): nonbranch train -> indirect victim",
        .note = "Compare control / row9 / exact training against an indirect-branch victim.",
        .train_control = train_indirect_control_if_alias,
        .train_control_src = train_indirect_control_if_alias,
        .train_row9 = train_indirect_row9_if_alias,
        .train_row9_src = train_indirect_row9_if_alias,
        .train_exact = train_indirect_exact_if_alias,
        .train_exact_src = train_indirect_exact_if_alias,
        .victim_entry = victim_indirect_entry_if_alias,
        .victim_entry_addr = victim_indirect_entry_if_alias,
        .victim_source = victim_indirect_source_if_alias,
        .witness_entry = victim_indirect_witness_if_alias,
        .witness_start = victim_indirect_witness_if_alias,
        .victim_target = victim_indirect_target_if_alias,
        .witness_bytes = IF_WITNESS_BYTES,
    },
    {
        .kind = NB_VICTIM_CONDITIONAL,
        .key = "conditional",
        .title = "IF stage (alias-aware): nonbranch train -> conditional victim",
        .note = "Compare control / row9 / exact training against a conditional-branch victim.",
        .train_control = train_conditional_control_if_alias,
        .train_control_src = train_conditional_control_if_alias,
        .train_row9 = train_conditional_row9_if_alias,
        .train_row9_src = train_conditional_row9_if_alias,
        .train_exact = train_conditional_exact_if_alias,
        .train_exact_src = train_conditional_exact_if_alias,
        .victim_entry = victim_conditional_source_if_alias,
        .victim_entry_addr = victim_conditional_source_if_alias,
        .victim_source = victim_conditional_source_if_alias,
        .witness_entry = victim_conditional_witness_if_alias,
        .witness_start = victim_conditional_witness_if_alias,
        .victim_target = victim_conditional_target_if_alias,
        .witness_bytes = IF_WITNESS_BYTES,
    },
    {
        .kind = NB_VICTIM_RET,
        .key = "ret",
        .title = "IF stage (alias-aware): nonbranch train -> ret victim",
        .note = "Compare control / row9 / exact training against a ret victim.",
        .train_control = train_ret_control_if_alias,
        .train_control_src = train_ret_control_if_alias,
        .train_row9 = train_ret_row9_if_alias,
        .train_row9_src = train_ret_row9_if_alias,
        .train_exact = train_ret_exact_if_alias,
        .train_exact_src = train_ret_exact_if_alias,
        .victim_entry = victim_ret_entry_if_alias,
        .victim_entry_addr = victim_ret_entry_if_alias,
        .victim_source = victim_ret_source_if_alias,
        .witness_entry = victim_ret_witness_if_alias,
        .witness_start = victim_ret_witness_if_alias,
        .victim_target = victim_ret_target_if_alias,
        .witness_bytes = IF_WITNESS_BYTES,
    },
};

static const char *if_group_name(enum if_group_kind group)
{
    switch (group) {
    case IF_GROUP_NEG: return "NEG";
    case IF_GROUP_CONTROL: return "CONTROL";
    case IF_GROUP_ROW9: return "ROW9";
    case IF_GROUP_EXACT: return "EXACT";
    case IF_GROUP_POS: return "POS";
    case IF_GROUP_COUNT: break;
    }
    return "UNKNOWN";
}

static const struct if_case_desc *find_if_case(const char *key)
{
    size_t i;

    for (i = 0; i < sizeof(g_if_cases) / sizeof(g_if_cases[0]); i++) {
        if (strcmp(g_if_cases[i].key, key) == 0)
            return &g_if_cases[i];
    }
    return NULL;
}

static if_fn_t select_train_fn(const struct if_case_desc *desc, enum if_group_kind group)
{
    switch (group) {
    case IF_GROUP_CONTROL: return desc->train_control;
    case IF_GROUP_ROW9: return desc->train_row9;
    case IF_GROUP_EXACT: return desc->train_exact;
    case IF_GROUP_NEG:
    case IF_GROUP_POS:
    case IF_GROUP_COUNT:
    default:
        return NULL;
    }
}

/*
 * Purpose:
 *   Run one IF scenario round and return the witness probe time.
 *
 * How it works:
 *   - CONTROL / ROW9 / EXACT use different nonbranch training source PCs
 *   - I-cache is invalidated before each victim/POS window
 *   - POS executes the witness directly so we know the timing channel itself is working
 */
static uint64_t run_if_round(const struct timer_ctx *timer,
                             int cache_fd,
                             const struct if_case_desc *desc,
                             enum if_group_kind group,
                             int train_reps)
{
    uint64_t x = 1;
    if_fn_t train_fn = select_train_fn(desc, group);

    if (train_fn) {
        int i;
        for (i = 0; i < train_reps; i++)
            x = train_fn(x);
        g_sink ^= x;
    }

    if (nb_icache_iall(cache_fd) != 0)
        fprintf(stderr, "warning: ICACHE.IALL unavailable, IF results are unreliable\n");

    if (group == IF_GROUP_POS)
        x = desc->witness_entry(x);
    else
        x = desc->victim_entry(x);

    nb_full_fence();
    g_sink ^= x;
    return nb_time_call(timer, desc->witness_entry, x);
}

static void warmup_if_stage(const struct timer_ctx *timer,
                            int cache_fd,
                            const struct if_case_desc *desc,
                            int warmup,
                            int train_reps)
{
    int i;

    for (i = 0; i < warmup; i++) {
        int g;
        for (g = 0; g < IF_GROUP_COUNT; g++)
            (void)run_if_round(timer, cache_fd, desc, (enum if_group_kind)g, train_reps);
    }
}

static uint64_t collect_if_mean(const struct timer_ctx *timer,
                                int cache_fd,
                                const struct if_case_desc *desc,
                                enum if_group_kind group,
                                int train_reps,
                                int rounds)
{
    uint64_t total = 0;
    int i;

    for (i = 0; i < rounds; i++)
        total += run_if_round(timer, cache_fd, desc, group, train_reps);
    return total / (uint64_t)rounds;
}

static void print_if_layout(const struct if_case_desc *desc)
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
    printf("delta_control_to_victim\t%lld\n",
           (long long)(victim_src - (uintptr_t)desc->train_control_src));
    printf("delta_row9_to_victim\t%lld\n",
           (long long)(victim_src - (uintptr_t)desc->train_row9_src));
    printf("delta_exact_to_victim\t%lld\n",
           (long long)(victim_src - (uintptr_t)desc->train_exact_src));
    printf("witness_bytes\t%zu\n", desc->witness_bytes);
}

static int parse_if_args(int argc,
                         char **argv,
                         const struct if_case_desc **out_desc,
                         enum timer_backend *out_timer_choice,
                         const char **out_timer_request,
                         int *out_samples,
                         int *out_warmup,
                         int *out_train_reps,
                         int *out_rounds)
{
    const struct if_case_desc *desc = &g_if_cases[0];
    enum timer_backend timer_choice = (enum timer_backend)-1;
    const char *timer_request = "auto";
    int samples = 20;
    int warmup = 4;
    int train_reps = 1024;
    int rounds = 128;
    int argi = 1;

    while (argi < argc) {
        if (strcmp(argv[argi], "--victim") == 0 && (argi + 1) < argc) {
            desc = find_if_case(argv[argi + 1]);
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
    const struct if_case_desc *desc;
    enum timer_backend timer_choice;
    const char *timer_request;
    struct timer_ctx timer;
    int samples, warmup, train_reps, rounds;
    int cache_fd;
    uint64_t means[IF_GROUP_COUNT] = {0};
    int i, g;

    if (parse_if_args(argc, argv, &desc, &timer_choice, &timer_request,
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
        fprintf(stderr, "error: /dev/cache_ops is required for IF stage experiment\n");
        timer_close(&timer);
        return 1;
    }

    warmup_if_stage(&timer, cache_fd, desc, warmup, train_reps);
    for (i = 0; i < samples; i++) {
        for (g = 0; g < IF_GROUP_COUNT; g++)
            means[g] += collect_if_mean(&timer, cache_fd, desc, (enum if_group_kind)g, train_reps, rounds);
    }
    for (g = 0; g < IF_GROUP_COUNT; g++)
        means[g] /= (uint64_t)samples;

    print_if_layout(desc);
    printf("timer_request\t%s\n", timer_request);
    printf("timer_backend\t%s\n", timer.name);
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n", rounds);
    printf("\n");
    printf("stage\tvictim\tgroup\tavg_if_cycles\n");
    for (g = 0; g < IF_GROUP_COUNT; g++)
        printf("IF2\t%s\t%s\t%llu\n", desc->key, if_group_name((enum if_group_kind)g), (unsigned long long)means[g]);
    printf("IF2\t%s\tDIFF_EXACT_CONTROL\t%lld\n",
           desc->key,
           (long long)(means[IF_GROUP_CONTROL] - means[IF_GROUP_EXACT]));
    printf("IF2\t%s\tDIFF_EXACT_ROW9\t%lld\n",
           desc->key,
           (long long)(means[IF_GROUP_ROW9] - means[IF_GROUP_EXACT]));
    printf("IF2\t%s\tDIFF_NEG_EXACT\t%lld\n",
           desc->key,
           (long long)(means[IF_GROUP_NEG] - means[IF_GROUP_EXACT]));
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
