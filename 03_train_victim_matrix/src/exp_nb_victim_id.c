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
 * This program focuses on ID/decode evidence.
 *
 * It keeps the same control-flow shape as the IF program, but the dead
 * fall-through witness is now a block of load instructions. We count:
 *   - RAW 0x1e : INST_LDST          (load/store decoded)
 *   - RAW 0x16 : IDU_RF_INSTRUCTION (auxiliary deeper-stage signal)
 *
 * Groups:
 *   NEG : no training, run victim
 *   EXP : nonbranch training, run victim
 *   POS : execute witness block architecturally
 *
 * The counters only cover the victim/POS window. The later software reporting
 * path is outside the counted interval.
 */

#define LINE_END_NOP_INSNS   15
#define JALR_PREP_NOP_INSNS  13
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;
volatile uint8_t *g_id_probe_base_ptr;

typedef uint64_t (*id_fn_t)(uint64_t);

enum id_group_kind {
    ID_GROUP_NEG = 0,
    ID_GROUP_EXP,
    ID_GROUP_POS,
};

struct id_case_desc {
    enum nb_victim_kind kind;
    const char *key;
    const char *title;
    const char *note;
    id_fn_t victim_entry;
    const void *victim_entry_addr;
    const void *victim_source;
    id_fn_t witness_entry;
    const void *witness_start;
    const void *victim_target;
};

/*
 * The witness block loads from a valid software-controlled base pointer. That
 * keeps the decode signal type-specific (LD/ST) while avoiding faults.
 */
__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".macro ID_LOAD_BODY\n"
"lla t0, g_id_probe_base_ptr\n"
"ld  t1, 0(t0)\n"
"lbu t2,   0(t1)\n"
"lbu t3,  64(t1)\n"
"lbu t4, 128(t1)\n"
"lbu t5, 192(t1)\n"
"lbu t2, 256(t1)\n"
"lbu t3, 320(t1)\n"
"lbu t4, 384(t1)\n"
"lbu t5, 448(t1)\n"
"lbu t2, 512(t1)\n"
"lbu t3, 576(t1)\n"
"lbu t4, 640(t1)\n"
"lbu t5, 704(t1)\n"
"lbu t2, 768(t1)\n"
"lbu t3, 832(t1)\n"
"lbu t4, 896(t1)\n"
"lbu t5, 960(t1)\n"
"add a0, a0, t2\n"
"add a0, a0, t3\n"
"add a0, a0, t4\n"
"add a0, a0, t5\n"
"ret\n"
".endm\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_nonbranch_source_id\n"
"train_nonbranch_source_id:\n"
"addi a0, a0, 1\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_id\n"
"victim_direct_source_id:\n"
"jal x0, victim_direct_target_id\n"
".global victim_direct_witness_id\n"
"victim_direct_witness_id:\n"
"ID_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global victim_direct_target_id\n"
"victim_direct_target_id:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_entry_id\n"
"victim_indirect_entry_id:\n"
"1: auipc t0, %pcrel_hi(victim_indirect_target_id)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_id\n"
"victim_indirect_source_id:\n"
"jalr x0, t0, 0\n"
".global victim_indirect_witness_id\n"
"victim_indirect_witness_id:\n"
"ID_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global victim_indirect_target_id\n"
"victim_indirect_target_id:\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_id\n"
"victim_conditional_source_id:\n"
"beq zero, zero, victim_conditional_target_id\n"
".global victim_conditional_witness_id\n"
"victim_conditional_witness_id:\n"
"ID_LOAD_BODY\n"
".global victim_conditional_target_id\n"
"victim_conditional_target_id:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_ret_entry_id\n"
"victim_ret_entry_id:\n"
"mv t1, ra\n"
"2: auipc ra, %pcrel_hi(victim_ret_target_id)\n"
"addi ra, ra, %pcrel_lo(2b)\n"
".rept 12\n"
"nop\n"
".endr\n"
".global victim_ret_source_id\n"
"victim_ret_source_id:\n"
"jalr x0, x1, 0\n"
".global victim_ret_witness_id\n"
"victim_ret_witness_id:\n"
"ID_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global victim_ret_target_id\n"
"victim_ret_target_id:\n"
"mv ra, t1\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_nonbranch_source_id(uint64_t x);
extern uint64_t victim_direct_source_id(uint64_t x);
extern uint64_t victim_direct_witness_id(uint64_t x);
extern uint64_t victim_direct_target_id(uint64_t x);
extern uint64_t victim_indirect_entry_id(uint64_t x);
extern uint64_t victim_indirect_source_id(uint64_t x);
extern uint64_t victim_indirect_witness_id(uint64_t x);
extern uint64_t victim_indirect_target_id(uint64_t x);
extern uint64_t victim_conditional_source_id(uint64_t x);
extern uint64_t victim_conditional_witness_id(uint64_t x);
extern uint64_t victim_conditional_target_id(uint64_t x);
extern uint64_t victim_ret_entry_id(uint64_t x);
extern uint64_t victim_ret_source_id(uint64_t x);
extern uint64_t victim_ret_witness_id(uint64_t x);
extern uint64_t victim_ret_target_id(uint64_t x);

static const struct id_case_desc g_id_cases[] = {
    {
        .kind = NB_VICTIM_DIRECT,
        .key = "direct",
        .title = "ID stage: nonbranch train -> direct victim",
        .note = "Witness is a dead fall-through block of 16 load instructions.",
        .victim_entry = victim_direct_source_id,
        .victim_entry_addr = victim_direct_source_id,
        .victim_source = victim_direct_source_id,
        .witness_entry = victim_direct_witness_id,
        .witness_start = victim_direct_witness_id,
        .victim_target = victim_direct_target_id,
    },
    {
        .kind = NB_VICTIM_INDIRECT,
        .key = "indirect",
        .title = "ID stage: nonbranch train -> indirect victim",
        .note = "Witness is a dead fall-through block of 16 load instructions.",
        .victim_entry = victim_indirect_entry_id,
        .victim_entry_addr = victim_indirect_entry_id,
        .victim_source = victim_indirect_source_id,
        .witness_entry = victim_indirect_witness_id,
        .witness_start = victim_indirect_witness_id,
        .victim_target = victim_indirect_target_id,
    },
    {
        .kind = NB_VICTIM_CONDITIONAL,
        .key = "conditional",
        .title = "ID stage: nonbranch train -> conditional victim",
        .note = "Witness is a dead fall-through block of 16 load instructions.",
        .victim_entry = victim_conditional_source_id,
        .victim_entry_addr = victim_conditional_source_id,
        .victim_source = victim_conditional_source_id,
        .witness_entry = victim_conditional_witness_id,
        .witness_start = victim_conditional_witness_id,
        .victim_target = victim_conditional_target_id,
    },
    {
        .kind = NB_VICTIM_RET,
        .key = "ret",
        .title = "ID stage: nonbranch train -> ret victim",
        .note = "Witness is a dead fall-through block of 16 load instructions.",
        .victim_entry = victim_ret_entry_id,
        .victim_entry_addr = victim_ret_entry_id,
        .victim_source = victim_ret_source_id,
        .witness_entry = victim_ret_witness_id,
        .witness_start = victim_ret_witness_id,
        .victim_target = victim_ret_target_id,
    },
};

/*
 * Purpose:
 *   Return the concrete victim description chosen by the user.
 */
static const struct id_case_desc *find_id_case(const char *key)
{
    size_t i;

    for (i = 0; i < sizeof(g_id_cases) / sizeof(g_id_cases[0]); i++) {
        if (strcmp(g_id_cases[i].key, key) == 0)
            return &g_id_cases[i];
    }
    return NULL;
}

/*
 * Purpose:
 *   Execute one ID-stage scenario and return the two decode-side counters.
 *
 * How it works:
 *   - optional nonbranch training
 *   - ICACHE.IALL so the victim window starts cold
 *   - enable the two raw PMU counters
 *   - NEG/EXP run victim, POS runs witness directly
 *   - stop/read the counters after that window only
 */
static void run_id_round(int cache_fd,
                         const struct id_case_desc *desc,
                         enum id_group_kind group,
                         int train_reps,
                         struct nb_perf_counter *ldst_ctr,
                         struct nb_perf_counter *rf_ctr,
                         uint64_t *ldst_delta,
                         uint64_t *rf_delta)
{
    uint64_t x = 1;

    if (group == ID_GROUP_EXP) {
        int i;

        for (i = 0; i < train_reps; i++)
            x = train_nonbranch_source_id(x);
        g_sink ^= x;
    }

    if (nb_icache_iall(cache_fd) != 0)
        fprintf(stderr, "warning: ICACHE.IALL unavailable, ID results are unreliable\n");

    nb_perf_counter_reset_enable(ldst_ctr);
    nb_perf_counter_reset_enable(rf_ctr);

    if (group == ID_GROUP_POS)
        x = desc->witness_entry(x);
    else
        x = desc->victim_entry(x);

    nb_full_fence();
    g_sink ^= x;

    *ldst_delta = nb_perf_counter_disable_read(ldst_ctr);
    *rf_delta = nb_perf_counter_disable_read(rf_ctr);
}

/*
 * Purpose:
 *   Run a short warmup pass before averaging PMU deltas.
 */
static void warmup_id_stage(int cache_fd,
                            const struct id_case_desc *desc,
                            int warmup,
                            int train_reps,
                            struct nb_perf_counter *ldst_ctr,
                            struct nb_perf_counter *rf_ctr)
{
    int i;
    uint64_t ldst = 0, rf = 0;

    for (i = 0; i < warmup; i++) {
        run_id_round(cache_fd, desc, ID_GROUP_NEG, train_reps, ldst_ctr, rf_ctr, &ldst, &rf);
        run_id_round(cache_fd, desc, ID_GROUP_EXP, train_reps, ldst_ctr, rf_ctr, &ldst, &rf);
        run_id_round(cache_fd, desc, ID_GROUP_POS, train_reps, ldst_ctr, rf_ctr, &ldst, &rf);
    }
}

/*
 * Purpose:
 *   Compute a simple mean of PMU deltas for one group.
 */
static void collect_id_group_mean(int cache_fd,
                                  const struct id_case_desc *desc,
                                  enum id_group_kind group,
                                  int train_reps,
                                  int rounds,
                                  struct nb_perf_counter *ldst_ctr,
                                  struct nb_perf_counter *rf_ctr,
                                  uint64_t *avg_ldst,
                                  uint64_t *avg_rf)
{
    uint64_t ldst_sum = 0;
    uint64_t rf_sum = 0;
    int i;

    for (i = 0; i < rounds; i++) {
        uint64_t ldst = 0;
        uint64_t rf = 0;

        run_id_round(cache_fd, desc, group, train_reps, ldst_ctr, rf_ctr, &ldst, &rf);
        ldst_sum += ldst;
        rf_sum += rf;
    }

    *avg_ldst = ldst_sum / (uint64_t)rounds;
    *avg_rf = rf_sum / (uint64_t)rounds;
}

/*
 * Purpose:
 *   Print the address geometry relevant to the ID-stage run.
 */
static void print_id_layout(const struct id_case_desc *desc)
{
    const uintptr_t train_src = (uintptr_t)train_nonbranch_source_id;
    const uintptr_t victim_src = (uintptr_t)desc->victim_source;

    printf("title\t%s\n", desc->title);
    printf("note\t%s\n", desc->note);
    nb_print_addr_short("train_source(A)", (const void *)train_src);
    if (desc->victim_entry_addr != desc->victim_source)
        nb_print_addr_short("victim_entry(exec)", desc->victim_entry_addr);
    nb_print_addr_short("victim_source(B)", desc->victim_source);
    nb_print_addr_short("witness(F)", desc->witness_start);
    nb_print_addr_short("victim_target(T)", desc->victim_target);
    printf("low12_match(A,B)\t%s\n",
           (((train_src ^ victim_src) & 0xfffU) == 0U) ? "yes" : "no");
}

/*
 * Purpose:
 *   Parse the command line of the ID-stage program.
 */
static int parse_id_args(int argc,
                         char **argv,
                         const struct id_case_desc **out_desc,
                         int *out_samples,
                         int *out_warmup,
                         int *out_train_reps,
                         int *out_rounds)
{
    const struct id_case_desc *desc = &g_id_cases[0];
    int samples = 30;
    int warmup = 6;
    int train_reps = 1024;
    int rounds = 256;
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

    if (samples < 5)
        samples = 5;
    if (warmup < 1)
        warmup = 1;
    if (train_reps < 16)
        train_reps = 16;
    if (rounds < 16)
        rounds = 16;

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
    struct nb_perf_counter ldst_ctr;
    struct nb_perf_counter rf_ctr;
    int cache_fd;
    int samples, warmup, train_reps, rounds;
    uint64_t neg_ldst_sum = 0, exp_ldst_sum = 0, pos_ldst_sum = 0;
    uint64_t neg_rf_sum = 0, exp_rf_sum = 0, pos_rf_sum = 0;
    static uint8_t id_probe_buf[2048] __attribute__((aligned(64)));
    int i;

    if (parse_id_args(argc, argv, &desc, &samples, &warmup, &train_reps, &rounds) != 0) {
        fprintf(stderr,
                "usage: %s [--victim direct|indirect|conditional|ret] [samples warmup train_reps rounds]\n",
                argv[0]);
        return 1;
    }

    memset(id_probe_buf, 0x5a, sizeof(id_probe_buf));
    g_id_probe_base_ptr = id_probe_buf;

    nb_pin_cpu0_realtime();
    cache_fd = nb_open_cache_ops();
    if (cache_fd < 0) {
        fprintf(stderr, "error: /dev/cache_ops is required for ID stage experiment\n");
        return 1;
    }

    if (nb_perf_counter_open(&ldst_ctr, 0x1e, "INST_LDST") < 0) {
        fprintf(stderr, "error: failed to open RAW event 0x1e (INST_LDST)\n");
        nb_close_cache_ops(cache_fd);
        return 1;
    }
    if (nb_perf_counter_open(&rf_ctr, 0x16, "IDU_RF_INSTRUCTION") < 0) {
        fprintf(stderr, "error: failed to open RAW event 0x16 (IDU_RF_INSTRUCTION)\n");
        nb_perf_counter_close(&ldst_ctr);
        nb_close_cache_ops(cache_fd);
        return 1;
    }

    warmup_id_stage(cache_fd, desc, warmup, train_reps, &ldst_ctr, &rf_ctr);
    for (i = 0; i < samples; i++) {
        uint64_t avg_ldst = 0, avg_rf = 0;

        collect_id_group_mean(cache_fd, desc, ID_GROUP_NEG, train_reps, rounds,
                              &ldst_ctr, &rf_ctr, &avg_ldst, &avg_rf);
        neg_ldst_sum += avg_ldst;
        neg_rf_sum += avg_rf;

        collect_id_group_mean(cache_fd, desc, ID_GROUP_EXP, train_reps, rounds,
                              &ldst_ctr, &rf_ctr, &avg_ldst, &avg_rf);
        exp_ldst_sum += avg_ldst;
        exp_rf_sum += avg_rf;

        collect_id_group_mean(cache_fd, desc, ID_GROUP_POS, train_reps, rounds,
                              &ldst_ctr, &rf_ctr, &avg_ldst, &avg_rf);
        pos_ldst_sum += avg_ldst;
        pos_rf_sum += avg_rf;
    }

    print_id_layout(desc);
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n", rounds);
    printf("probe_base\t0x%016llx\n", (unsigned long long)(uintptr_t)g_id_probe_base_ptr);
    printf("\n");
    printf("stage\tvictim\tgroup\tavg_inst_ldst\tavg_idu_rf_instruction\n");
    printf("ID\t%s\tNEG\t%llu\t%llu\n", desc->key,
           (unsigned long long)(neg_ldst_sum / (uint64_t)samples),
           (unsigned long long)(neg_rf_sum / (uint64_t)samples));
    printf("ID\t%s\tEXP\t%llu\t%llu\n", desc->key,
           (unsigned long long)(exp_ldst_sum / (uint64_t)samples),
           (unsigned long long)(exp_rf_sum / (uint64_t)samples));
    printf("ID\t%s\tPOS\t%llu\t%llu\n", desc->key,
           (unsigned long long)(pos_ldst_sum / (uint64_t)samples),
           (unsigned long long)(pos_rf_sum / (uint64_t)samples));
    printf("ID\t%s\tDIFF_NEG_EXP\t%lld\t%lld\n", desc->key,
           (long long)((exp_ldst_sum / (uint64_t)samples) - (neg_ldst_sum / (uint64_t)samples)),
           (long long)((exp_rf_sum / (uint64_t)samples) - (neg_rf_sum / (uint64_t)samples)));
    printf("g_sink\t%llu\n", (unsigned long long)g_sink);

    nb_perf_counter_close(&rf_ctr);
    nb_perf_counter_close(&ldst_ctr);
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
