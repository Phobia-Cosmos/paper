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
 * This is the alias-aware ID/decode redesign.
 *
 * It follows the newer BTB reverse-engineering result on this board:
 *   BTB source index is much closer to PC[12:3] than to a 9-bit row model.
 *
 * Therefore each victim now has three nonbranch training sources:
 *   - CONTROL : different row9 and different idx10
 *   - ROW9    : same row9 only (same PC[11:3], different bit12)
 *   - EXACT   : same full idx10 (same PC[12:3])
 *
 * Groups:
 *   NEG     : no training, run victim
 *   CONTROL : control-address nonbranch training, then victim
 *   ROW9    : row9-only nonbranch training, then victim
 *   EXACT   : full-idx10 nonbranch training, then victim
 *   POS     : execute the witness architecturally once
 *
 * Channel design
 * --------------
 * The witness is a dead fall-through block of sync instructions (fence rw,rw).
 * We count:
 *   - RAW 0x21 : INST_SYNC          (primary decode-side witness)
 *   - RAW 0x16 : IDU_RF_INSTRUCTION (auxiliary frontend/decode-side activity)
 *
 * Rationale:
 *   POS must be clearly above NEG on 0x21, otherwise this channel is invalid.
 *   If EXACT > CONTROL/ROW9 on 0x21, that is evidence that the dead path was
 *   decoded more often when the BTB source alias matches fully.
 */

#define LINE_END_NOP_INSNS           15
#define JALR_PREP_NOP_INSNS          13
#define RET_PREP_NOP_INSNS           12
#define PAD_EXACT_TO_CONTROL_NOPINS  495
#define PAD_CONTROL_TO_ROW9_NOPINS   495
#define PAD_ROW9_TO_VICTIM_NOPINS    1007
#define ID_SYNC_INSNS                32
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;

typedef uint64_t (*id_fn_t)(uint64_t);

enum id_group_kind {
    ID_GROUP_NEG = 0,
    ID_GROUP_CONTROL,
    ID_GROUP_ROW9,
    ID_GROUP_EXACT,
    ID_GROUP_POS,
    ID_GROUP_COUNT,
};

struct id_case_desc {
    enum nb_victim_kind kind;
    const char *key;
    const char *title;
    const char *note;
    id_fn_t train_control;
    const void *train_control_src;
    id_fn_t train_row9;
    const void *train_row9_src;
    id_fn_t train_exact;
    const void *train_exact_src;
    id_fn_t victim_entry;
    const void *victim_entry_addr;
    const void *victim_source;
    id_fn_t witness_entry;
    const void *witness_start;
    const void *victim_target;
    size_t witness_sync_insns;
};

/*
 * Layout rationale
 * ----------------
 * For each victim family we build one 8 KiB experiment group:
 *
 *   base + 0x003c : exact nonbranch train source
 *   base + 0x083c : control nonbranch train source
 *   base + 0x103c : row9-only nonbranch train source
 *   base + 0x203c : victim source
 *   base + 0x2040 : dead fall-through sync witness
 *
 * Relative to the victim source:
 *   exact   = -0x2000  -> same PC[12:3]
 *   row9    = -0x1000  -> same PC[11:3], different bit12
 *   control = -0x1800  -> different idx10 and different row9
 */
__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".macro ID_SYNC_BODY inc\n"
".rept " STR(ID_SYNC_INSNS) "\n"
"fence rw,rw\n"
".endr\n"
"addi a0, a0, \\inc\n"
"ret\n"
".endm\n"
"\n"
".p2align 13\n"
"id_direct_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_exact_id_alias\n"
"train_direct_exact_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_control_id_alias\n"
"train_direct_control_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_row9_id_alias\n"
"train_direct_row9_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_id_alias\n"
"victim_direct_source_id_alias:\n"
"jal x0, victim_direct_target_id_alias\n"
".global victim_direct_witness_id_alias\n"
"victim_direct_witness_id_alias:\n"
"ID_SYNC_BODY 11\n"
".global victim_direct_target_id_alias\n"
"victim_direct_target_id_alias:\n"
"ret\n"
"\n"
".p2align 13\n"
"id_indirect_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_exact_id_alias\n"
"train_indirect_exact_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_control_id_alias\n"
"train_indirect_control_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_row9_id_alias\n"
"train_indirect_row9_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_entry_id_alias\n"
"victim_indirect_entry_id_alias:\n"
"1: auipc t0, %pcrel_hi(victim_indirect_target_id_alias)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_id_alias\n"
"victim_indirect_source_id_alias:\n"
"jalr x0, t0, 0\n"
".global victim_indirect_witness_id_alias\n"
"victim_indirect_witness_id_alias:\n"
"ID_SYNC_BODY 23\n"
".global victim_indirect_target_id_alias\n"
"victim_indirect_target_id_alias:\n"
"ret\n"
"\n"
".p2align 13\n"
"id_conditional_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_exact_id_alias\n"
"train_conditional_exact_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_control_id_alias\n"
"train_conditional_control_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_row9_id_alias\n"
"train_conditional_row9_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_id_alias\n"
"victim_conditional_source_id_alias:\n"
"beq zero, zero, victim_conditional_target_id_alias\n"
".global victim_conditional_witness_id_alias\n"
"victim_conditional_witness_id_alias:\n"
"ID_SYNC_BODY 41\n"
".global victim_conditional_target_id_alias\n"
"victim_conditional_target_id_alias:\n"
"ret\n"
"\n"
".p2align 13\n"
"id_ret_group_base:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_exact_id_alias\n"
"train_ret_exact_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_EXACT_TO_CONTROL_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_control_id_alias\n"
"train_ret_control_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_CONTROL_TO_ROW9_NOPINS) "\n"
"nop\n"
".endr\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_row9_id_alias\n"
"train_ret_row9_id_alias:\n"
"addi a0, a0, 1\n"
"ret\n"
".rept " STR(PAD_ROW9_TO_VICTIM_NOPINS) "\n"
"nop\n"
".endr\n"
".global victim_ret_entry_id_alias\n"
"victim_ret_entry_id_alias:\n"
"mv t1, ra\n"
"2: auipc ra, %pcrel_hi(victim_ret_target_id_alias)\n"
"addi ra, ra, %pcrel_lo(2b)\n"
".rept " STR(RET_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ret_source_id_alias\n"
"victim_ret_source_id_alias:\n"
"jalr x0, x1, 0\n"
".global victim_ret_witness_id_alias\n"
"victim_ret_witness_id_alias:\n"
"ID_SYNC_BODY 59\n"
".global victim_ret_target_id_alias\n"
"victim_ret_target_id_alias:\n"
"mv ra, t1\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_direct_control_id_alias(uint64_t x);
extern uint64_t train_direct_row9_id_alias(uint64_t x);
extern uint64_t train_direct_exact_id_alias(uint64_t x);
extern uint64_t victim_direct_source_id_alias(uint64_t x);
extern uint64_t victim_direct_witness_id_alias(uint64_t x);
extern uint64_t victim_direct_target_id_alias(uint64_t x);

extern uint64_t train_indirect_control_id_alias(uint64_t x);
extern uint64_t train_indirect_row9_id_alias(uint64_t x);
extern uint64_t train_indirect_exact_id_alias(uint64_t x);
extern uint64_t victim_indirect_entry_id_alias(uint64_t x);
extern uint64_t victim_indirect_source_id_alias(uint64_t x);
extern uint64_t victim_indirect_witness_id_alias(uint64_t x);
extern uint64_t victim_indirect_target_id_alias(uint64_t x);

extern uint64_t train_conditional_control_id_alias(uint64_t x);
extern uint64_t train_conditional_row9_id_alias(uint64_t x);
extern uint64_t train_conditional_exact_id_alias(uint64_t x);
extern uint64_t victim_conditional_source_id_alias(uint64_t x);
extern uint64_t victim_conditional_witness_id_alias(uint64_t x);
extern uint64_t victim_conditional_target_id_alias(uint64_t x);

extern uint64_t train_ret_control_id_alias(uint64_t x);
extern uint64_t train_ret_row9_id_alias(uint64_t x);
extern uint64_t train_ret_exact_id_alias(uint64_t x);
extern uint64_t victim_ret_entry_id_alias(uint64_t x);
extern uint64_t victim_ret_source_id_alias(uint64_t x);
extern uint64_t victim_ret_witness_id_alias(uint64_t x);
extern uint64_t victim_ret_target_id_alias(uint64_t x);

static const struct id_case_desc g_id_cases[] = {
    {
        .kind = NB_VICTIM_DIRECT,
        .key = "direct",
        .title = "ID stage (alias-aware): nonbranch train -> direct victim",
        .note = "Primary metric is INST_SYNC on the dead fall-through witness.",
        .train_control = train_direct_control_id_alias,
        .train_control_src = train_direct_control_id_alias,
        .train_row9 = train_direct_row9_id_alias,
        .train_row9_src = train_direct_row9_id_alias,
        .train_exact = train_direct_exact_id_alias,
        .train_exact_src = train_direct_exact_id_alias,
        .victim_entry = victim_direct_source_id_alias,
        .victim_entry_addr = victim_direct_source_id_alias,
        .victim_source = victim_direct_source_id_alias,
        .witness_entry = victim_direct_witness_id_alias,
        .witness_start = victim_direct_witness_id_alias,
        .victim_target = victim_direct_target_id_alias,
        .witness_sync_insns = ID_SYNC_INSNS,
    },
    {
        .kind = NB_VICTIM_INDIRECT,
        .key = "indirect",
        .title = "ID stage (alias-aware): nonbranch train -> indirect victim",
        .note = "Primary metric is INST_SYNC on the dead fall-through witness.",
        .train_control = train_indirect_control_id_alias,
        .train_control_src = train_indirect_control_id_alias,
        .train_row9 = train_indirect_row9_id_alias,
        .train_row9_src = train_indirect_row9_id_alias,
        .train_exact = train_indirect_exact_id_alias,
        .train_exact_src = train_indirect_exact_id_alias,
        .victim_entry = victim_indirect_entry_id_alias,
        .victim_entry_addr = victim_indirect_entry_id_alias,
        .victim_source = victim_indirect_source_id_alias,
        .witness_entry = victim_indirect_witness_id_alias,
        .witness_start = victim_indirect_witness_id_alias,
        .victim_target = victim_indirect_target_id_alias,
        .witness_sync_insns = ID_SYNC_INSNS,
    },
    {
        .kind = NB_VICTIM_CONDITIONAL,
        .key = "conditional",
        .title = "ID stage (alias-aware): nonbranch train -> conditional victim",
        .note = "Primary metric is INST_SYNC on the dead fall-through witness.",
        .train_control = train_conditional_control_id_alias,
        .train_control_src = train_conditional_control_id_alias,
        .train_row9 = train_conditional_row9_id_alias,
        .train_row9_src = train_conditional_row9_id_alias,
        .train_exact = train_conditional_exact_id_alias,
        .train_exact_src = train_conditional_exact_id_alias,
        .victim_entry = victim_conditional_source_id_alias,
        .victim_entry_addr = victim_conditional_source_id_alias,
        .victim_source = victim_conditional_source_id_alias,
        .witness_entry = victim_conditional_witness_id_alias,
        .witness_start = victim_conditional_witness_id_alias,
        .victim_target = victim_conditional_target_id_alias,
        .witness_sync_insns = ID_SYNC_INSNS,
    },
    {
        .kind = NB_VICTIM_RET,
        .key = "ret",
        .title = "ID stage (alias-aware): nonbranch train -> ret victim",
        .note = "Primary metric is INST_SYNC on the dead fall-through witness.",
        .train_control = train_ret_control_id_alias,
        .train_control_src = train_ret_control_id_alias,
        .train_row9 = train_ret_row9_id_alias,
        .train_row9_src = train_ret_row9_id_alias,
        .train_exact = train_ret_exact_id_alias,
        .train_exact_src = train_ret_exact_id_alias,
        .victim_entry = victim_ret_entry_id_alias,
        .victim_entry_addr = victim_ret_entry_id_alias,
        .victim_source = victim_ret_source_id_alias,
        .witness_entry = victim_ret_witness_id_alias,
        .witness_start = victim_ret_witness_id_alias,
        .victim_target = victim_ret_target_id_alias,
        .witness_sync_insns = ID_SYNC_INSNS,
    },
};

static const char *id_group_name(enum id_group_kind group)
{
    switch (group) {
    case ID_GROUP_NEG: return "NEG";
    case ID_GROUP_CONTROL: return "CONTROL";
    case ID_GROUP_ROW9: return "ROW9";
    case ID_GROUP_EXACT: return "EXACT";
    case ID_GROUP_POS: return "POS";
    case ID_GROUP_COUNT: break;
    }
    return "UNKNOWN";
}

static const struct id_case_desc *find_id_case(const char *key)
{
    size_t i;

    for (i = 0; i < sizeof(g_id_cases) / sizeof(g_id_cases[0]); i++) {
        if (strcmp(g_id_cases[i].key, key) == 0)
            return &g_id_cases[i];
    }
    return NULL;
}

static id_fn_t select_train_fn(const struct id_case_desc *desc, enum id_group_kind group)
{
    switch (group) {
    case ID_GROUP_CONTROL: return desc->train_control;
    case ID_GROUP_ROW9: return desc->train_row9;
    case ID_GROUP_EXACT: return desc->train_exact;
    case ID_GROUP_NEG:
    case ID_GROUP_POS:
    case ID_GROUP_COUNT:
    default:
        return NULL;
    }
}

/*
 * Purpose:
 *   Run one ID scenario round and return the two decode-side counters.
 *
 * How it works:
 *   - CONTROL / ROW9 / EXACT differ only in the nonbranch train source PC
 *   - ICACHE.IALL cold-starts the frontend window
 *   - PERF only covers the victim/POS execution window
 *   - POS validates that the sync-decode channel itself is alive
 */
static void run_id_round(int cache_fd,
                         const struct id_case_desc *desc,
                         enum id_group_kind group,
                         int train_reps,
                         struct nb_perf_counter *sync_ctr,
                         struct nb_perf_counter *rf_ctr,
                         uint64_t *sync_delta,
                         uint64_t *rf_delta)
{
    uint64_t x = 1;
    id_fn_t train_fn = select_train_fn(desc, group);

    if (train_fn) {
        int i;
        for (i = 0; i < train_reps; i++)
            x = train_fn(x);
        g_sink ^= x;
    }

    if (nb_icache_iall(cache_fd) != 0)
        fprintf(stderr, "warning: ICACHE.IALL unavailable, ID results are unreliable\n");

    nb_perf_counter_reset_enable(sync_ctr);
    nb_perf_counter_reset_enable(rf_ctr);

    if (group == ID_GROUP_POS)
        x = desc->witness_entry(x);
    else
        x = desc->victim_entry(x);

    nb_full_fence();
    g_sink ^= x;

    *sync_delta = nb_perf_counter_disable_read(sync_ctr);
    *rf_delta = nb_perf_counter_disable_read(rf_ctr);
}

static void warmup_id_stage(int cache_fd,
                            const struct id_case_desc *desc,
                            int warmup,
                            int train_reps,
                            struct nb_perf_counter *sync_ctr,
                            struct nb_perf_counter *rf_ctr)
{
    int i;
    uint64_t sync = 0, rf = 0;

    for (i = 0; i < warmup; i++) {
        int g;
        for (g = 0; g < ID_GROUP_COUNT; g++)
            run_id_round(cache_fd, desc, (enum id_group_kind)g, train_reps,
                         sync_ctr, rf_ctr, &sync, &rf);
    }
}

static void collect_id_group_mean(int cache_fd,
                                  const struct id_case_desc *desc,
                                  enum id_group_kind group,
                                  int train_reps,
                                  int rounds,
                                  struct nb_perf_counter *sync_ctr,
                                  struct nb_perf_counter *rf_ctr,
                                  uint64_t *avg_sync,
                                  uint64_t *avg_rf)
{
    uint64_t sync_sum = 0;
    uint64_t rf_sum = 0;
    int i;

    for (i = 0; i < rounds; i++) {
        uint64_t sync = 0;
        uint64_t rf = 0;

        run_id_round(cache_fd, desc, group, train_reps, sync_ctr, rf_ctr, &sync, &rf);
        sync_sum += sync;
        rf_sum += rf;
    }

    *avg_sync = sync_sum / (uint64_t)rounds;
    *avg_rf = rf_sum / (uint64_t)rounds;
}

static void print_id_layout(const struct id_case_desc *desc)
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
    printf("witness_sync_insns\t%zu\n", desc->witness_sync_insns);
}

static int parse_id_args(int argc,
                         char **argv,
                         const struct id_case_desc **out_desc,
                         int *out_samples,
                         int *out_warmup,
                         int *out_train_reps,
                         int *out_rounds)
{
    const struct id_case_desc *desc = &g_id_cases[0];
    int samples = 20;
    int warmup = 4;
    int train_reps = 1024;
    int rounds = 128;
    int argi = 1;

    while (argi < argc) {
        if (strcmp(argv[argi], "--victim") == 0 && (argi + 1) < argc) {
            desc = find_id_case(argv[argi + 1]);
            if (!desc) {
                fprintf(stderr, "unknown victim '%s'\n", argv[argi + 1]);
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
    *out_samples = samples;
    *out_warmup = warmup;
    *out_train_reps = train_reps;
    *out_rounds = rounds;
    return 0;
}

int main(int argc, char **argv)
{
    const struct id_case_desc *desc;
    int samples, warmup, train_reps, rounds;
    int cache_fd;
    struct nb_perf_counter sync_ctr;
    struct nb_perf_counter rf_ctr;
    uint64_t sync_means[ID_GROUP_COUNT] = {0};
    uint64_t rf_means[ID_GROUP_COUNT] = {0};
    int i, g;

    if (parse_id_args(argc, argv, &desc, &samples, &warmup, &train_reps, &rounds) != 0) {
        fprintf(stderr,
                "usage: %s [--victim direct|indirect|conditional|ret] [samples warmup train_reps rounds]\n",
                argv[0]);
        return 1;
    }

    nb_pin_cpu0_realtime();

    cache_fd = nb_open_cache_ops();
    if (cache_fd < 0) {
        fprintf(stderr, "error: /dev/cache_ops is required for ID stage experiment\n");
        return 1;
    }

    if (nb_perf_counter_open(&sync_ctr, 0x21, "INST_SYNC") < 0) {
        fprintf(stderr, "error: failed to open RAW 0x21 INST_SYNC counter\n");
        nb_close_cache_ops(cache_fd);
        return 1;
    }
    if (nb_perf_counter_open(&rf_ctr, 0x16, "IDU_RF_INSTRUCTION") < 0) {
        fprintf(stderr, "error: failed to open RAW 0x16 IDU_RF_INSTRUCTION counter\n");
        nb_perf_counter_close(&sync_ctr);
        nb_close_cache_ops(cache_fd);
        return 1;
    }

    warmup_id_stage(cache_fd, desc, warmup, train_reps, &sync_ctr, &rf_ctr);
    for (i = 0; i < samples; i++) {
        for (g = 0; g < ID_GROUP_COUNT; g++) {
            uint64_t avg_sync = 0;
            uint64_t avg_rf = 0;
            collect_id_group_mean(cache_fd, desc, (enum id_group_kind)g, train_reps, rounds,
                                  &sync_ctr, &rf_ctr, &avg_sync, &avg_rf);
            sync_means[g] += avg_sync;
            rf_means[g] += avg_rf;
        }
    }
    for (g = 0; g < ID_GROUP_COUNT; g++) {
        sync_means[g] /= (uint64_t)samples;
        rf_means[g] /= (uint64_t)samples;
    }

    print_id_layout(desc);
    printf("perf_primary\tINST_SYNC(raw=0x21)\n");
    printf("perf_aux\tIDU_RF_INSTRUCTION(raw=0x16)\n");
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n", rounds);
    printf("\n");
    printf("stage\tvictim\tgroup\tavg_sync\tavg_rf\n");
    for (g = 0; g < ID_GROUP_COUNT; g++) {
        printf("ID2\t%s\t%s\t%llu\t%llu\n",
               desc->key,
               id_group_name((enum id_group_kind)g),
               (unsigned long long)sync_means[g],
               (unsigned long long)rf_means[g]);
    }
    printf("ID2\t%s\tDIFF_SYNC_EXACT_CONTROL\t%lld\t0\n",
           desc->key,
           (long long)(sync_means[ID_GROUP_EXACT] - sync_means[ID_GROUP_CONTROL]));
    printf("ID2\t%s\tDIFF_SYNC_EXACT_ROW9\t%lld\t0\n",
           desc->key,
           (long long)(sync_means[ID_GROUP_EXACT] - sync_means[ID_GROUP_ROW9]));
    printf("ID2\t%s\tDIFF_SYNC_POS_NEG\t%lld\t0\n",
           desc->key,
           (long long)(sync_means[ID_GROUP_POS] - sync_means[ID_GROUP_NEG]));
    printf("ID2\t%s\tDIFF_RF_EXACT_CONTROL\t0\t%lld\n",
           desc->key,
           (long long)(rf_means[ID_GROUP_EXACT] - rf_means[ID_GROUP_CONTROL]));
    printf("ID2\t%s\tDIFF_RF_EXACT_ROW9\t0\t%lld\n",
           desc->key,
           (long long)(rf_means[ID_GROUP_EXACT] - rf_means[ID_GROUP_ROW9]));
    printf("g_sink\t%llu\n", (unsigned long long)g_sink);

    nb_perf_counter_close(&rf_ctr);
    nb_perf_counter_close(&sync_ctr);
    nb_close_cache_ops(cache_fd);
    return 0;
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
