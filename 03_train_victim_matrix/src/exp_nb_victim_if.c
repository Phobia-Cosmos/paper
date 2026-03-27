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
 * This program only tries to prove the IF stage.
 *
 *   train = nonbranch
 *   victim = {direct, indirect, conditional, ret}
 *   signal = after victim runs, is the dead fall-through witness block hotter
 *            in the I-cache than without training?
 *
 * The measurement is intentionally simple:
 * - NEG: no training, execute victim, then time witness block
 * - EXP: nonbranch training, execute victim, then time witness block
 * - POS: execute witness block architecturally once, then time it again
 *
 * Output is a small tab-separated table of mean probe times.
 */

#define LINE_END_NOP_INSNS   15
#define JALR_PREP_NOP_INSNS  13
#define IF_WITNESS_GROUPS    16
#define IF_WITNESS_BYTES     (IF_WITNESS_GROUPS * 4 * 4)
#define STR1(x) #x
#define STR(x) STR1(x)

static volatile uint64_t g_sink;

typedef uint64_t (*if_fn_t)(uint64_t);

enum if_group_kind {
    IF_GROUP_NEG = 0,
    IF_GROUP_EXP,
    IF_GROUP_POS,
};

struct if_case_desc {
    enum nb_victim_kind kind;
    const char *key;
    const char *title;
    const char *note;
    if_fn_t victim_entry;
    const void *victim_entry_addr;
    const void *victim_source;
    if_fn_t witness_entry;
    const void *witness_start;
    const void *victim_target;
    size_t witness_bytes;
};

/*
 * Assembly layout rationale
 * -------------------------
 * Every victim source is shaped so the source instruction sits at offset 60 of
 * a 64-byte line. The dead fall-through witness then starts at the next line.
 * This makes the probe geometry clean: if the frontend fetches the fall-through
 * path, the witness lines can warm independently of the source line.
 */
__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_nonbranch_source_if\n"
"train_nonbranch_source_if:\n"
"addi a0, a0, 1\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_if\n"
"victim_direct_source_if:\n"
"jal x0, victim_direct_target_if\n"
".global victim_direct_witness_if\n"
"victim_direct_witness_if:\n"
".rept " STR(IF_WITNESS_GROUPS) "\n"
"addi a0, a0, 11\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_direct_target_if\n"
"victim_direct_target_if:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_entry_if\n"
"victim_indirect_entry_if:\n"
"1: auipc t0, %pcrel_hi(victim_indirect_target_if)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_if\n"
"victim_indirect_source_if:\n"
"jalr x0, t0, 0\n"
".global victim_indirect_witness_if\n"
"victim_indirect_witness_if:\n"
".rept " STR(IF_WITNESS_GROUPS) "\n"
"addi a0, a0, 23\n"
"addi a0, a0, 29\n"
"addi a0, a0, 31\n"
"addi a0, a0, 37\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_target_if\n"
"victim_indirect_target_if:\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_if\n"
"victim_conditional_source_if:\n"
"beq zero, zero, victim_conditional_target_if\n"
".global victim_conditional_witness_if\n"
"victim_conditional_witness_if:\n"
".rept " STR(IF_WITNESS_GROUPS) "\n"
"addi a0, a0, 41\n"
"addi a0, a0, 43\n"
"addi a0, a0, 47\n"
"addi a0, a0, 53\n"
".endr\n"
"ret\n"
".global victim_conditional_target_if\n"
"victim_conditional_target_if:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_ret_entry_if\n"
"victim_ret_entry_if:\n"
"mv t1, ra\n"
"2: auipc ra, %pcrel_hi(victim_ret_target_if)\n"
"addi ra, ra, %pcrel_lo(2b)\n"
".rept 12\n"
"nop\n"
".endr\n"
".global victim_ret_source_if\n"
"victim_ret_source_if:\n"
"jalr x0, x1, 0\n"
".global victim_ret_witness_if\n"
"victim_ret_witness_if:\n"
".rept " STR(IF_WITNESS_GROUPS) "\n"
"addi a0, a0, 59\n"
"addi a0, a0, 61\n"
"addi a0, a0, 67\n"
"addi a0, a0, 71\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_ret_target_if\n"
"victim_ret_target_if:\n"
"mv ra, t1\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_nonbranch_source_if(uint64_t x);
extern uint64_t victim_direct_source_if(uint64_t x);
extern uint64_t victim_direct_witness_if(uint64_t x);
extern uint64_t victim_direct_target_if(uint64_t x);
extern uint64_t victim_indirect_entry_if(uint64_t x);
extern uint64_t victim_indirect_source_if(uint64_t x);
extern uint64_t victim_indirect_witness_if(uint64_t x);
extern uint64_t victim_indirect_target_if(uint64_t x);
extern uint64_t victim_conditional_source_if(uint64_t x);
extern uint64_t victim_conditional_witness_if(uint64_t x);
extern uint64_t victim_conditional_target_if(uint64_t x);
extern uint64_t victim_ret_entry_if(uint64_t x);
extern uint64_t victim_ret_source_if(uint64_t x);
extern uint64_t victim_ret_witness_if(uint64_t x);
extern uint64_t victim_ret_target_if(uint64_t x);

static const struct if_case_desc g_if_cases[] = {
    {
        .kind = NB_VICTIM_DIRECT,
        .key = "direct",
        .title = "IF stage: nonbranch train -> direct victim",
        .note = "Victim source is jal x0,target; witness is the dead fall-through block after jal.",
        .victim_entry = victim_direct_source_if,
        .victim_entry_addr = victim_direct_source_if,
        .victim_source = victim_direct_source_if,
        .witness_entry = victim_direct_witness_if,
        .witness_start = victim_direct_witness_if,
        .victim_target = victim_direct_target_if,
        .witness_bytes = IF_WITNESS_BYTES,
    },
    {
        .kind = NB_VICTIM_INDIRECT,
        .key = "indirect",
        .title = "IF stage: nonbranch train -> indirect victim",
        .note = "Victim source is jalr x0,t0,0; witness is the dead fall-through block after jalr.",
        .victim_entry = victim_indirect_entry_if,
        .victim_entry_addr = victim_indirect_entry_if,
        .victim_source = victim_indirect_source_if,
        .witness_entry = victim_indirect_witness_if,
        .witness_start = victim_indirect_witness_if,
        .victim_target = victim_indirect_target_if,
        .witness_bytes = IF_WITNESS_BYTES,
    },
    {
        .kind = NB_VICTIM_CONDITIONAL,
        .key = "conditional",
        .title = "IF stage: nonbranch train -> conditional victim",
        .note = "Victim source is always-taken beq zero,zero,target; witness is the dead fall-through block.",
        .victim_entry = victim_conditional_source_if,
        .victim_entry_addr = victim_conditional_source_if,
        .victim_source = victim_conditional_source_if,
        .witness_entry = victim_conditional_witness_if,
        .witness_start = victim_conditional_witness_if,
        .victim_target = victim_conditional_target_if,
        .witness_bytes = IF_WITNESS_BYTES,
    },
    {
        .kind = NB_VICTIM_RET,
        .key = "ret",
        .title = "IF stage: nonbranch train -> ret victim",
        .note = "Victim source is ret (jalr x0,x1,0); witness is the dead fall-through block after ret.",
        .victim_entry = victim_ret_entry_if,
        .victim_entry_addr = victim_ret_entry_if,
        .victim_source = victim_ret_source_if,
        .witness_entry = victim_ret_witness_if,
        .witness_start = victim_ret_witness_if,
        .victim_target = victim_ret_target_if,
        .witness_bytes = IF_WITNESS_BYTES,
    },
};

/*
 * Purpose:
 *   Resolve the user-selected victim family into the concrete victim/witness
 *   entry points used by the IF experiment.
 *
 * How it works:
 *   We linearly scan the small static table above. There are only four victim
 *   families, so a tiny linear lookup is clearer than additional machinery.
 */
static const struct if_case_desc *find_if_case(const char *key)
{
    size_t i;

    for (i = 0; i < sizeof(g_if_cases) / sizeof(g_if_cases[0]); i++) {
        if (strcmp(g_if_cases[i].key, key) == 0)
            return &g_if_cases[i];
    }
    return NULL;
}

/*
 * Purpose:
 *   Run one IF scenario round and return the witness probe time.
 *
 * How it works:
 *   - EXP: execute the nonbranch training source many times
 *   - all groups: invalidate I-cache with IALL
 *   - NEG/EXP: execute victim
 *   - POS: execute witness directly once so it becomes the hot reference
 *   - finally time the witness by calling it once more
 */
static uint64_t run_if_round(const struct timer_ctx *timer,
                             int cache_fd,
                             const struct if_case_desc *desc,
                             enum if_group_kind group,
                             int train_reps)
{
    uint64_t x = 1;

    if (group == IF_GROUP_EXP) {
        int i;

        for (i = 0; i < train_reps; i++)
            x = train_nonbranch_source_if(x);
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

/*
 * Purpose:
 *   Run a few warmup rounds so the scheduler, TLBs and surrounding software
 *   state settle before we start averaging.
 *
 * How it works:
 *   We simply execute NEG, EXP and POS in sequence a handful of times.
 */
static void warmup_if_stage(const struct timer_ctx *timer,
                            int cache_fd,
                            const struct if_case_desc *desc,
                            int warmup,
                            int train_reps)
{
    int i;

    for (i = 0; i < warmup; i++) {
        (void)run_if_round(timer, cache_fd, desc, IF_GROUP_NEG, train_reps);
        (void)run_if_round(timer, cache_fd, desc, IF_GROUP_EXP, train_reps);
        (void)run_if_round(timer, cache_fd, desc, IF_GROUP_POS, train_reps);
    }
}

/*
 * Purpose:
 *   Collect a simple arithmetic mean for one group.
 *
 * How it works:
 *   We repeat run_if_round() 'rounds' times and divide the accumulated probe
 *   time by the number of rounds. No percentiles or heavier statistics are used
 *   here because the user requested a simpler, easier-to-read stage program.
 */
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

/*
 * Purpose:
 *   Print the static layout information needed to review one IF experiment.
 *
 * How it works:
 *   The address lines shown here let us verify:
 *   - where the training source sits
 *   - where the victim source sits
 *   - where the witness block starts
 *   - whether train/victim low 12 bits match
 */
static void print_if_layout(const struct if_case_desc *desc)
{
    const uintptr_t train_src = (uintptr_t)train_nonbranch_source_if;
    const uintptr_t victim_src = (uintptr_t)desc->victim_source;
    const uintptr_t witness = (uintptr_t)desc->witness_start;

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
    printf("B_to_F_bytes\t%lld\n", (long long)(witness - victim_src));
    printf("witness_bytes\t%zu\n", desc->witness_bytes);
}

/*
 * Purpose:
 *   Parse the small command line supported by the IF stage program.
 *
 * How it works:
 *   Supported options:
 *   - --victim <direct|indirect|conditional|ret>
 *   - --timer  <auto|rdcycle|perf|rdtime|clock>
 *   Positional integers:
 *   - samples warmup train_reps rounds
 */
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
    int samples = 40;
    int warmup = 8;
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

    if (samples < 5)
        samples = 5;
    if (warmup < 1)
        warmup = 1;
    if (train_reps < 16)
        train_reps = 16;
    if (rounds < 8)
        rounds = 8;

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
    uint64_t neg_sum = 0;
    uint64_t exp_sum = 0;
    uint64_t pos_sum = 0;
    int i;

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
        neg_sum += collect_if_mean(&timer, cache_fd, desc, IF_GROUP_NEG, train_reps, rounds);
        exp_sum += collect_if_mean(&timer, cache_fd, desc, IF_GROUP_EXP, train_reps, rounds);
        pos_sum += collect_if_mean(&timer, cache_fd, desc, IF_GROUP_POS, train_reps, rounds);
    }

    print_if_layout(desc);
    printf("timer_request\t%s\n", timer_request);
    printf("timer_backend\t%s\n", timer.name);
    printf("samples\t%d\n", samples);
    printf("warmup\t%d\n", warmup);
    printf("train_reps\t%d\n", train_reps);
    printf("rounds_per_sample\t%d\n", rounds);
    printf("\n");
    printf("stage\tvictim\tgroup\tavg_if_cycles\n");
    printf("IF\t%s\tNEG\t%llu\n", desc->key, (unsigned long long)(neg_sum / (uint64_t)samples));
    printf("IF\t%s\tEXP\t%llu\n", desc->key, (unsigned long long)(exp_sum / (uint64_t)samples));
    printf("IF\t%s\tPOS\t%llu\n", desc->key, (unsigned long long)(pos_sum / (uint64_t)samples));
    printf("IF\t%s\tDIFF_NEG_EXP\t%lld\n",
           desc->key,
           (long long)((neg_sum / (uint64_t)samples) - (exp_sum / (uint64_t)samples)));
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
