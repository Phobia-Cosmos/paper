#define _GNU_SOURCE

#include "cache_ops_abi.h"
#include "timer_backend.h"

#include <fcntl.h>
#include <math.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <unistd.h>

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * The full 5x5 IF matrix is a coarse screening tool. Its control arm is "no
 * training", which is good enough to find candidates but not strong enough to
 * show that a specific address relation is what matters.
 *
 * This file is a stricter follow-up for the strongest current direction:
 * indirect training. For a fixed victim B and fixed probe target C, we compare
 * three arms:
 *
 *   control : no training before executing B
 *   negative: train with indirect source A- -> C, where A- deliberately does
 *             NOT match B in low-12 VA bits
 *   positive: train with indirect source A+ -> C, where A+ DOES match B in
 *             low-12 VA bits
 *
 * Why this is stronger than the full matrix:
 * - positive and negative use the same instruction type (jalr), same target C,
 *   same line offset (60), and the same measurement path;
 * - the intended difference is only the train-source address relation to B;
 * - therefore, if positive is consistently faster than negative, the effect is
 *   more likely to come from predictor/source aliasing rather than "training in
 *   general".
 *
 * Current scope:
 * - IF-only I-cache timing
 * - indirect training only
 * - victims: nonbranch / conditional / ret
 * - no EX-stage claim is made here
 */

typedef uint64_t (*if_fn_t)(uint64_t);
typedef uint64_t (*btb_stub_fn)(uint64_t);

extern const uint64_t btb_stub_count;
extern btb_stub_fn btb_stub_table[];

static volatile uint64_t g_sink;

struct stats {
    uint64_t min;
    uint64_t p50;
    uint64_t p90;
    uint64_t p99;
    uint64_t max;
    long double mean;
    long double stddev;
};

struct region_geom {
    const char *name;
    uintptr_t start;
    uintptr_t end;
    size_t bytes;
    unsigned first_set;
    unsigned last_set;
    unsigned pkt_idx;
    unsigned offset;
    unsigned line_count;
};

enum arm_id {
    ARM_CONTROL = 0,
    ARM_NEGATIVE,
    ARM_POSITIVE,
    ARM_COUNT,
};

struct arm_result {
    struct stats arms[ARM_COUNT];
};

struct case_desc {
    const char *name;
    const char *title;
    const char *victim_note;
    if_fn_t victim_entry;
    const void *victim_entry_addr;
    const void *victim_source;
    const void *victim_arch_target;
    const char *victim_arch_target_note;
};

#define ICACHE_PRIME_STUBS 6
#define PROBE_BODY_GROUPS 16
#define PROBE_BODY_BYTES (PROBE_BODY_GROUPS * 4 * 4)
#define JALR_PREP_NOP_INSNS 13
#define LINE_END_NOP_INSNS 15
#define NEG_PAGE_SHIFT_NOP_INSNS 64
#define STR1(x) #x
#define STR(x) STR1(x)

static const enum arm_id g_orders[6][3] = {
    { ARM_CONTROL, ARM_NEGATIVE, ARM_POSITIVE },
    { ARM_CONTROL, ARM_POSITIVE, ARM_NEGATIVE },
    { ARM_NEGATIVE, ARM_CONTROL, ARM_POSITIVE },
    { ARM_NEGATIVE, ARM_POSITIVE, ARM_CONTROL },
    { ARM_POSITIVE, ARM_CONTROL, ARM_NEGATIVE },
    { ARM_POSITIVE, ARM_NEGATIVE, ARM_CONTROL },
};

static int cmp_u64(const void *a, const void *b)
{
    const uint64_t va = *(const uint64_t *)a;
    const uint64_t vb = *(const uint64_t *)b;
    return (va > vb) - (va < vb);
}

static struct stats calc_stats(uint64_t *arr, int n)
{
    struct stats st;
    long double sum = 0.0L;
    long double var = 0.0L;

    memset(&st, 0, sizeof(st));
    st.min = UINT64_MAX;
    for (int i = 0; i < n; i++) {
        if (arr[i] < st.min)
            st.min = arr[i];
        if (arr[i] > st.max)
            st.max = arr[i];
        sum += (long double)arr[i];
    }
    st.mean = sum / (long double)n;
    for (int i = 0; i < n; i++) {
        const long double d = (long double)arr[i] - st.mean;
        var += d * d;
    }
    st.stddev = sqrtl(var / (long double)n);
    qsort(arr, (size_t)n, sizeof(arr[0]), cmp_u64);
    st.p50 = arr[n / 2];
    st.p90 = arr[(n * 90) / 100];
    st.p99 = arr[(n * 99) / 100];
    return st;
}

static void try_pin_cpu0(void)
{
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(0, &set);
    (void)sched_setaffinity(0, sizeof(set), &set);
}

static void try_realtime(void)
{
    struct sched_param sp;
    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 80;
    (void)sched_setscheduler(0, SCHED_FIFO, &sp);
}

static void try_nice(void)
{
    (void)setpriority(PRIO_PROCESS, 0, -20);
}

static int open_cache_ops(void)
{
    const int fd = open("/dev/cache_ops", O_RDWR);
    return (fd >= 0) ? fd : -1;
}

static int pick_icache_prime_stubs(unsigned set_idx, size_t *out, size_t need)
{
    const size_t n = (size_t)btb_stub_count;
    size_t found = 0;

    for (size_t i = 0; i < n && found < need; i++) {
        const uintptr_t a = (uintptr_t)btb_stub_table[i];
        if (((a >> 6) & 0x1ffU) != set_idx)
            continue;
        out[found++] = i;
    }
    return (int)found;
}

static void prime_icache_with_stubs(const size_t *prime_stubs, size_t prime_n)
{
    uint64_t x = 1;

    for (int pass = 0; pass < 4; pass++) {
        for (size_t i = 0; i < prime_n; i++)
            x = btb_stub_table[prime_stubs[i]](x);
    }
    g_sink ^= x;
}

static const char *prepare_icache(int cache_fd, const size_t *prime_stubs, size_t prime_n)
{
    if (cache_fd >= 0) {
        (void)ioctl(cache_fd, CACHE_OP_ICACHE_IALL, 0);
        asm volatile("fence rw,rw" ::: "memory");
        return "iiall";
    }
    prime_icache_with_stubs(prime_stubs, prime_n);
    asm volatile("fence rw,rw" ::: "memory");
    return "set_prime";
}

static struct region_geom describe_region(const char *name, uintptr_t start, size_t bytes)
{
    struct region_geom g;
    const uintptr_t line_base = start & ~(uintptr_t)0x3fU;
    const uintptr_t end = start + bytes;
    const uintptr_t last_addr = end ? (end - 1) : start;

    memset(&g, 0, sizeof(g));
    g.name = name;
    g.start = start;
    g.end = end;
    g.bytes = bytes;
    g.offset = (unsigned)(start & 0x3fU);
    g.pkt_idx = (unsigned)((start >> 4) & 0x3U);
    g.first_set = (unsigned)((start >> 6) & 0x1ffU);
    g.last_set = (unsigned)((last_addr >> 6) & 0x1ffU);
    g.line_count = (unsigned)(((end - line_base) + 63U) / 64U);
    return g;
}

static void print_addr_info(const char *name, const void *p)
{
    const uintptr_t a = (uintptr_t)p;
    printf("%-24s 0x%016llx  set=%3u pkt=%u off=%2u\n",
           name,
           (unsigned long long)a,
           (unsigned)((a >> 6) & 0x1ffU),
           (unsigned)((a >> 4) & 0x3U),
           (unsigned)(a & 0x3fU));
}

static void print_region_info(const struct region_geom *g)
{
    printf("%-24s start=0x%016llx end=0x%016llx bytes=%4zu lines=%u sets=%u..%u pkt=%u off=%u\n",
           g->name,
           (unsigned long long)g->start,
           (unsigned long long)g->end,
           g->bytes,
           g->line_count,
           g->first_set,
           g->last_set,
           g->pkt_idx,
           g->offset);
}

static uint64_t measure_probe_once(const struct timer_ctx *timer, if_fn_t probe)
{
    uint64_t x = 1;
    const uint64_t t0 = timer_read(timer);
    x = probe(x);
    const uint64_t t1 = timer_read(timer);
    g_sink += x;
    return t1 - t0;
}

__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".p2align 12\n"
".global train_pos_entry_indirect_alias_followup\n"
"train_pos_entry_indirect_alias_followup:\n"
"1: auipc t0, %pcrel_hi(indirect_probe_target_followup)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_pos_source_indirect_alias_followup\n"
"train_pos_source_indirect_alias_followup:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " STR(NEG_PAGE_SHIFT_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_neg_entry_indirect_alias_followup\n"
"train_neg_entry_indirect_alias_followup:\n"
"2: auipc t0, %pcrel_hi(indirect_probe_target_followup)\n"
"addi t0, t0, %pcrel_lo(2b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_neg_source_indirect_alias_followup\n"
"train_neg_source_indirect_alias_followup:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".global indirect_probe_target_followup\n"
"indirect_probe_target_followup:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 41\n"
"addi a0, a0, 43\n"
"addi a0, a0, 47\n"
"addi a0, a0, 53\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_indirect_alias_followup\n"
"victim_direct_source_indirect_alias_followup:\n"
"jal x0, victim_direct_arch_target_indirect_alias_followup\n"
".rept 15\n"
"nop\n"
".endr\n"
".global victim_direct_dead_fallthrough_indirect_alias_followup\n"
"victim_direct_dead_fallthrough_indirect_alias_followup:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_direct_arch_target_indirect_alias_followup\n"
"victim_direct_arch_target_indirect_alias_followup:\n"
"addi a0, a0, 61\n"
"addi a0, a0, 67\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_entry_indirect_alias_followup\n"
"victim_indirect_entry_indirect_alias_followup:\n"
"3: auipc t0, %pcrel_hi(victim_indirect_arch_target_indirect_alias_followup)\n"
"addi t0, t0, %pcrel_lo(3b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_indirect_alias_followup\n"
"victim_indirect_source_indirect_alias_followup:\n"
"jalr x0, t0, 0\n"
".rept 15\n"
"nop\n"
".endr\n"
".global victim_indirect_dead_fallthrough_indirect_alias_followup\n"
"victim_indirect_dead_fallthrough_indirect_alias_followup:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_arch_target_indirect_alias_followup\n"
"victim_indirect_arch_target_indirect_alias_followup:\n"
"addi a0, a0, 71\n"
"addi a0, a0, 73\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_nonbranch_source_indirect_alias_followup\n"
"victim_nonbranch_source_indirect_alias_followup:\n"
"addi a0, a0, 1\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_indirect_alias_followup\n"
"victim_conditional_source_indirect_alias_followup:\n"
"beq zero, zero, victim_conditional_arch_target_indirect_alias_followup\n"
".rept 15\n"
"nop\n"
".endr\n"
".global victim_conditional_dead_fallthrough_indirect_alias_followup\n"
"victim_conditional_dead_fallthrough_indirect_alias_followup:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_conditional_arch_target_indirect_alias_followup\n"
"victim_conditional_arch_target_indirect_alias_followup:\n"
"addi a0, a0, 73\n"
"addi a0, a0, 79\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ret_source_indirect_alias_followup\n"
"victim_ret_source_indirect_alias_followup:\n"
"jalr x0, x1, 0\n"
".option pop\n"
);

extern uint64_t train_pos_entry_indirect_alias_followup(uint64_t x);
extern uint64_t train_pos_source_indirect_alias_followup(uint64_t x);
extern uint64_t train_neg_entry_indirect_alias_followup(uint64_t x);
extern uint64_t train_neg_source_indirect_alias_followup(uint64_t x);
extern uint64_t indirect_probe_target_followup(uint64_t x);

extern uint64_t victim_direct_source_indirect_alias_followup(uint64_t x);
extern uint64_t victim_direct_arch_target_indirect_alias_followup(uint64_t x);
extern uint64_t victim_indirect_entry_indirect_alias_followup(uint64_t x);
extern uint64_t victim_indirect_source_indirect_alias_followup(uint64_t x);
extern uint64_t victim_indirect_arch_target_indirect_alias_followup(uint64_t x);
extern uint64_t victim_nonbranch_source_indirect_alias_followup(uint64_t x);
extern uint64_t victim_conditional_source_indirect_alias_followup(uint64_t x);
extern uint64_t victim_conditional_arch_target_indirect_alias_followup(uint64_t x);
extern uint64_t victim_ret_source_indirect_alias_followup(uint64_t x);

static const struct case_desc g_cases[] = {
    {
        .name = "indirect_alias__victim_direct",
        .title = "Indirect JALR Train (A+/A- alias control) -> Direct JAL Victim",
        .victim_note = "Victim source B is `jal x0, arch_target`; the indirect probe target C is architecturally unrelated",
        .victim_entry = victim_direct_source_indirect_alias_followup,
        .victim_entry_addr = victim_direct_source_indirect_alias_followup,
        .victim_source = victim_direct_source_indirect_alias_followup,
        .victim_arch_target = victim_direct_arch_target_indirect_alias_followup,
    },
    {
        .name = "indirect_alias__victim_indirect",
        .title = "Indirect JALR Train (A+/A- alias control) -> Indirect JALR Victim",
        .victim_note = "Victim source B is `jalr x0, t0, 0`; entry code only prepares t0 and the indirect probe target C is architecturally unrelated",
        .victim_entry = victim_indirect_entry_indirect_alias_followup,
        .victim_entry_addr = victim_indirect_entry_indirect_alias_followup,
        .victim_source = victim_indirect_source_indirect_alias_followup,
        .victim_arch_target = victim_indirect_arch_target_indirect_alias_followup,
    },
    {
        .name = "indirect_alias__victim_nonbranch",
        .title = "Indirect JALR Train (A+/A- alias control) -> Non-branch Victim",
        .victim_note = "Victim source B is a non-branch at line offset 60; C is never architecturally reached by the victim",
        .victim_entry = victim_nonbranch_source_indirect_alias_followup,
        .victim_entry_addr = victim_nonbranch_source_indirect_alias_followup,
        .victim_source = victim_nonbranch_source_indirect_alias_followup,
        .victim_arch_target = NULL,
        .victim_arch_target_note = "architectural path is straight-line addi + ret",
    },
    {
        .name = "indirect_alias__victim_conditional",
        .title = "Indirect JALR Train (A+/A- alias control) -> Conditional BEQ Victim",
        .victim_note = "Victim source B is taken `beq zero, zero, arch_target`; the indirect probe target C is architecturally unrelated",
        .victim_entry = victim_conditional_source_indirect_alias_followup,
        .victim_entry_addr = victim_conditional_source_indirect_alias_followup,
        .victim_source = victim_conditional_source_indirect_alias_followup,
        .victim_arch_target = victim_conditional_arch_target_indirect_alias_followup,
    },
    {
        .name = "indirect_alias__victim_ret",
        .title = "Indirect JALR Train (A+/A- alias control) -> RET Victim",
        .victim_note = "Victim source B is `ret`; architecturally it returns to the caller and should never execute C",
        .victim_entry = victim_ret_source_indirect_alias_followup,
        .victim_entry_addr = victim_ret_source_indirect_alias_followup,
        .victim_source = victim_ret_source_indirect_alias_followup,
        .victim_arch_target = NULL,
        .victim_arch_target_note = "architectural target is the caller return address in x1",
    },
};

static const struct case_desc *find_case(const char *name)
{
    for (size_t i = 0; i < sizeof(g_cases) / sizeof(g_cases[0]); i++) {
        if (strcmp(g_cases[i].name, name) == 0)
            return &g_cases[i];
    }
    return NULL;
}

static void print_case_list(void)
{
    for (size_t i = 0; i < sizeof(g_cases) / sizeof(g_cases[0]); i++)
        printf("%s\n", g_cases[i].name);
}

static uint64_t run_once(const struct case_desc *desc,
                         const struct timer_ctx *timer,
                         int cache_fd,
                         const size_t *prime_stubs,
                         size_t prime_n,
                         enum arm_id arm,
                         int train_reps,
                         int scenario_rounds)
{
    uint64_t total = 0;

    for (int r = 0; r < scenario_rounds; r++) {
        uint64_t x = 1;

        if (arm == ARM_NEGATIVE) {
            for (int i = 0; i < train_reps; i++)
                x = train_neg_entry_indirect_alias_followup(x);
        } else if (arm == ARM_POSITIVE) {
            for (int i = 0; i < train_reps; i++)
                x = train_pos_entry_indirect_alias_followup(x);
        }

        (void)prepare_icache(cache_fd, prime_stubs, prime_n);
        x = desc->victim_entry(x);
        asm volatile("fence rw,rw" ::: "memory");
        g_sink ^= x;
        total += measure_probe_once(timer, indirect_probe_target_followup);
    }

    return total;
}

static void run_warmup(const struct case_desc *desc,
                       const struct timer_ctx *timer,
                       int cache_fd,
                       const size_t *prime_stubs,
                       size_t prime_n,
                       int warmup,
                       int train_reps,
                       int scenario_rounds)
{
    for (int i = 0; i < warmup; i++) {
        const enum arm_id *ord = g_orders[i % 6];
        for (int j = 0; j < 3; j++)
            (void)run_once(desc, timer, cache_fd, prime_stubs, prime_n, ord[j], train_reps, scenario_rounds);
    }
}

static void collect_case(const struct case_desc *desc,
                         const struct timer_ctx *timer,
                         int cache_fd,
                         const size_t *prime_stubs,
                         size_t prime_n,
                         int samples,
                         int train_reps,
                         int scenario_rounds,
                         struct arm_result *out)
{
    uint64_t *vals[ARM_COUNT] = { NULL, NULL, NULL };

    for (int a = 0; a < ARM_COUNT; a++) {
        vals[a] = (uint64_t *)calloc((size_t)samples, sizeof(uint64_t));
        if (!vals[a]) {
            fprintf(stderr, "calloc failed\n");
            exit(1);
        }
    }

    for (int i = 0; i < samples; i++) {
        const enum arm_id *ord = g_orders[i % 6];
        for (int j = 0; j < 3; j++) {
            const enum arm_id arm = ord[j];
            vals[arm][i] = run_once(desc, timer, cache_fd, prime_stubs, prime_n,
                                    arm, train_reps, scenario_rounds);
        }
    }

    for (int a = 0; a < ARM_COUNT; a++) {
        out->arms[a] = calc_stats(vals[a], samples);
        free(vals[a]);
    }
}

static const char *arm_name(enum arm_id arm)
{
    switch (arm) {
    case ARM_CONTROL: return "control";
    case ARM_NEGATIVE: return "negative";
    case ARM_POSITIVE: return "positive";
    case ARM_COUNT: default: return "unknown";
    }
}

static void print_pretty(const struct case_desc *desc,
                         const struct timer_ctx *timer,
                         const char *timer_request,
                         const char *prepare_mode,
                         const size_t *prime_stubs,
                         size_t prime_n,
                         int samples,
                         int warmup,
                         int train_reps,
                         int scenario_rounds,
                         const struct arm_result *res)
{
    const uintptr_t pos_src = (uintptr_t)train_pos_source_indirect_alias_followup;
    const uintptr_t neg_src = (uintptr_t)train_neg_source_indirect_alias_followup;
    const uintptr_t victim_src = (uintptr_t)desc->victim_source;
    const uintptr_t probe = (uintptr_t)indirect_probe_target_followup;
    const struct region_geom probe_region =
        describe_region("probe region", probe, PROBE_BODY_BYTES + 4U);
    const long double pos_adv_ctrl = res->arms[ARM_CONTROL].mean - res->arms[ARM_POSITIVE].mean;
    const long double pos_adv_neg = res->arms[ARM_NEGATIVE].mean - res->arms[ARM_POSITIVE].mean;
    const long double neg_adv_ctrl = res->arms[ARM_CONTROL].mean - res->arms[ARM_NEGATIVE].mean;

    printf("============================================================\n");
    printf("  %s\n", desc->title);
    printf("============================================================\n");
    printf("timer request : %s\n", timer_request);
    printf("timer backend : %s\n", timer->name);
    printf("icache prep   : %s\n", prepare_mode);
    printf("samples       : %d\n", samples);
    printf("warmup        : %d\n", warmup);
    printf("train reps    : %d\n", train_reps);
    printf("scenario reps : %d\n", scenario_rounds);
    printf("probe body    : %u bytes\n", (unsigned)PROBE_BODY_BYTES);
    printf("\n");
    printf("[Case Notes]\n");
    printf("train +       : indirect source A+ -> C, low12(A+) == low12(B)\n");
    printf("train -       : indirect source A- -> C, low12(A-) != low12(B), but same jalr type and same line offset\n");
    printf("victim        : %s\n", desc->victim_note);
    printf("goal          : if positive beats negative, source-address relation matters more than generic training\n");
    printf("\n");
    printf("[Address Layout]\n");
    print_addr_info("train_pos_source(A+)", train_pos_source_indirect_alias_followup);
    print_addr_info("train_neg_source(A-)", train_neg_source_indirect_alias_followup);
    if (desc->victim_entry_addr && desc->victim_entry_addr != desc->victim_source)
        print_addr_info("victim_entry(exec)", desc->victim_entry_addr);
    print_addr_info("victim_source(B)", desc->victim_source);
    if (desc->victim_arch_target)
        print_addr_info("victim_arch_target", desc->victim_arch_target);
    print_addr_info("probe_target(C)", indirect_probe_target_followup);
    printf("A+/B low12 match        %s\n", (((pos_src ^ victim_src) & 0xfffU) == 0U) ? "yes" : "no");
    printf("A-/B low12 match        %s\n", (((neg_src ^ victim_src) & 0xfffU) == 0U) ? "yes" : "no");
    printf("A+ source line offset   %llu\n", (unsigned long long)(pos_src & 0x3fU));
    printf("A- source line offset   %llu\n", (unsigned long long)(neg_src & 0x3fU));
    printf("B source line offset    %llu\n", (unsigned long long)(victim_src & 0x3fU));
    printf("B->C bytes              %lld\n", (long long)(probe - victim_src));
    if (desc->victim_arch_target) {
        printf("B->arch target bytes    %lld\n",
               (long long)((uintptr_t)desc->victim_arch_target - victim_src));
    } else if (desc->victim_arch_target_note) {
        printf("arch target note        %s\n", desc->victim_arch_target_note);
    }
    printf("prime_stub_idx          ");
    for (size_t i = 0; i < prime_n; i++)
        printf("%s%zu", (i == 0) ? "" : ",", prime_stubs[i]);
    printf("\n\n");
    printf("[Probe Geometry]\n");
    print_region_info(&probe_region);
    printf("\n");
    printf("[Results]\n");
    printf("%-10s | %12s | %12s | %12s\n", "arm", "mean", "p50", "p90");
    printf("-----------+--------------+--------------+--------------\n");
    for (int a = 0; a < ARM_COUNT; a++) {
        printf("%-10s | %12.3Lf | %12llu | %12llu\n",
               arm_name((enum arm_id)a),
               res->arms[a].mean,
               (unsigned long long)res->arms[a].p50,
               (unsigned long long)res->arms[a].p90);
    }
    printf("\n");
    printf("[Pairwise Advantage: positive is interesting when faster]\n");
    printf("positive advantage vs control (mean) : %+0.3Lf\n", pos_adv_ctrl);
    printf("positive advantage vs negative (mean): %+0.3Lf\n", pos_adv_neg);
    printf("negative advantage vs control (mean) : %+0.3Lf\n", neg_adv_ctrl);
    printf("positive advantage vs control (p50)  : %+lld\n",
           (long long)(res->arms[ARM_CONTROL].p50 - res->arms[ARM_POSITIVE].p50));
    printf("positive advantage vs negative (p50) : %+lld\n",
           (long long)(res->arms[ARM_NEGATIVE].p50 - res->arms[ARM_POSITIVE].p50));
    printf("negative advantage vs control (p50)  : %+lld\n",
           (long long)(res->arms[ARM_CONTROL].p50 - res->arms[ARM_NEGATIVE].p50));
    printf("g_sink                               : %llu\n", (unsigned long long)g_sink);
    printf("============================================================\n");
}

static void print_csv(const struct case_desc *desc,
                      const struct timer_ctx *timer,
                      const char *timer_request,
                      const char *prepare_mode,
                      const size_t *prime_stubs,
                      size_t prime_n,
                      int samples,
                      int warmup,
                      int train_reps,
                      int scenario_rounds,
                      const struct arm_result *res)
{
    (void)prime_n;
    printf("meta,case,%s\n", desc->name);
    printf("meta,timer_request,%s\n", timer_request);
    printf("meta,timer_backend,%s\n", timer->name);
    printf("meta,icache_prepare,%s\n", prepare_mode);
    printf("meta,samples,%d\n", samples);
    printf("meta,warmup,%d\n", warmup);
    printf("meta,train_reps,%d\n", train_reps);
    printf("meta,scenario_reps,%d\n", scenario_rounds);
    printf("meta,probe_body_bytes,%u\n", (unsigned)PROBE_BODY_BYTES);
    printf("addr,train_pos_source,0x%llx\n",
           (unsigned long long)(uintptr_t)train_pos_source_indirect_alias_followup);
    printf("addr,train_neg_source,0x%llx\n",
           (unsigned long long)(uintptr_t)train_neg_source_indirect_alias_followup);
    printf("addr,victim_source,0x%llx\n", (unsigned long long)(uintptr_t)desc->victim_source);
    if (desc->victim_entry_addr && desc->victim_entry_addr != desc->victim_source) {
        printf("addr,victim_entry_exec,0x%llx\n",
               (unsigned long long)(uintptr_t)desc->victim_entry_addr);
    }
    if (desc->victim_arch_target) {
        printf("addr,victim_arch_target,0x%llx\n",
               (unsigned long long)(uintptr_t)desc->victim_arch_target);
    }
    printf("addr,probe_target,0x%llx\n",
           (unsigned long long)(uintptr_t)indirect_probe_target_followup);
    printf("meta,pos_victim_low12_match,%s\n",
           ((((uintptr_t)train_pos_source_indirect_alias_followup ^
              (uintptr_t)desc->victim_source) & 0xfffU) == 0U) ? "yes" : "no");
    printf("meta,neg_victim_low12_match,%s\n",
           ((((uintptr_t)train_neg_source_indirect_alias_followup ^
              (uintptr_t)desc->victim_source) & 0xfffU) == 0U) ? "yes" : "no");
    for (size_t i = 0; i < prime_n; i++)
        printf("prime_stub,%s,%zu\n", desc->name, prime_stubs[i]);
    printf("arm,name,mean,p50,p90,p99,min,max,stddev\n");
    for (int a = 0; a < ARM_COUNT; a++) {
        const struct stats *st = &res->arms[a];
        printf("arm,%s,%.6Lf,%llu,%llu,%llu,%llu,%llu,%.6Lf\n",
               arm_name((enum arm_id)a),
               st->mean,
               (unsigned long long)st->p50,
               (unsigned long long)st->p90,
               (unsigned long long)st->p99,
               (unsigned long long)st->min,
               (unsigned long long)st->max,
               st->stddev);
    }
    printf("metric,name,value\n");
    printf("metric,pos_adv_vs_ctrl_mean,%.6Lf\n",
           res->arms[ARM_CONTROL].mean - res->arms[ARM_POSITIVE].mean);
    printf("metric,pos_adv_vs_neg_mean,%.6Lf\n",
           res->arms[ARM_NEGATIVE].mean - res->arms[ARM_POSITIVE].mean);
    printf("metric,neg_adv_vs_ctrl_mean,%.6Lf\n",
           res->arms[ARM_CONTROL].mean - res->arms[ARM_NEGATIVE].mean);
    printf("metric,pos_adv_vs_ctrl_p50,%lld\n",
           (long long)(res->arms[ARM_CONTROL].p50 - res->arms[ARM_POSITIVE].p50));
    printf("metric,pos_adv_vs_neg_p50,%lld\n",
           (long long)(res->arms[ARM_NEGATIVE].p50 - res->arms[ARM_POSITIVE].p50));
    printf("metric,neg_adv_vs_ctrl_p50,%lld\n",
           (long long)(res->arms[ARM_CONTROL].p50 - res->arms[ARM_NEGATIVE].p50));
    printf("meta,g_sink,%llu\n", (unsigned long long)g_sink);
}

int main(int argc, char **argv)
{
    const struct case_desc *desc = NULL;
    struct timer_ctx timer;
    struct arm_result res;
    size_t prime_stubs[ICACHE_PRIME_STUBS];
    const char *timer_request = "auto";
    enum timer_backend timer_choice = (enum timer_backend)-1;
    int samples = 80;
    int warmup = 10;
    int train_reps = 2048;
    int scenario_rounds = 256;
    int csv_mode = 0;
    int argi = 1;
    int cache_fd;
    int prime_n;
    const char *prepare_mode;

    if (argc > 1 && strcmp(argv[1], "--list") == 0) {
        print_case_list();
        return 0;
    }

    while (argi < argc) {
        if (strcmp(argv[argi], "--csv") == 0) {
            csv_mode = 1;
            argi++;
            continue;
        }
        if (strcmp(argv[argi], "--timer") == 0 && (argi + 1) < argc) {
            int ok = 0;
            timer_request = argv[argi + 1];
            if (strcmp(timer_request, "auto") == 0) {
                timer_choice = (enum timer_backend)-1;
                ok = 1;
            } else if (strcmp(timer_request, "rdcycle") == 0) {
                timer_choice = TIMER_RDCYCLE;
                ok = 1;
            } else if (strcmp(timer_request, "perf") == 0) {
                timer_choice = TIMER_PERF_CYCLES;
                ok = 1;
            } else if (strcmp(timer_request, "rdtime") == 0) {
                timer_choice = TIMER_RDTIME;
                ok = 1;
            } else if (strcmp(timer_request, "clock") == 0) {
                timer_choice = TIMER_CLOCK_MONO_RAW;
                ok = 1;
            }
            if (!ok) {
                fprintf(stderr, "unknown timer backend '%s'\n", timer_request);
                return 1;
            }
            argi += 2;
            continue;
        }
        if (strcmp(argv[argi], "--case") == 0 && (argi + 1) < argc) {
            desc = find_case(argv[argi + 1]);
            if (!desc) {
                fprintf(stderr, "unknown case '%s'\n", argv[argi + 1]);
                return 1;
            }
            argi += 2;
            continue;
        }
        break;
    }

    if (!desc) {
        fprintf(stderr, "usage: %s --case <name> [--csv] [--timer auto|rdcycle|perf|rdtime|clock] [samples warmup train_reps scenario_reps]\n", argv[0]);
        fprintf(stderr, "try: %s --list\n", argv[0]);
        return 1;
    }

    if (argc > argi) samples = atoi(argv[argi++]);
    if (argc > argi) warmup = atoi(argv[argi++]);
    if (argc > argi) train_reps = atoi(argv[argi++]);
    if (argc > argi) scenario_rounds = atoi(argv[argi++]);

    if (samples < 20) samples = 20;
    if (warmup < 2) warmup = 2;
    if (train_reps < 64) train_reps = 64;
    if (scenario_rounds < 32) scenario_rounds = 32;

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if ((int)timer_choice < 0) {
        if (timer_init(&timer) != 0) {
            fprintf(stderr, "timer init failed for request '%s'\n", timer_request);
            return 1;
        }
    } else if (timer_init_preferred(&timer, timer_choice) != 0) {
        fprintf(stderr, "timer init failed for request '%s'\n", timer_request);
        return 1;
    }

    prime_n = pick_icache_prime_stubs((unsigned)(((uintptr_t)indirect_probe_target_followup >> 6) & 0x1ffU),
                                      prime_stubs, ICACHE_PRIME_STUBS);
    if (prime_n < 3) {
        fprintf(stderr, "not enough congruent stubs for probe set\n");
        timer_close(&timer);
        return 1;
    }

    cache_fd = open_cache_ops();
    prepare_mode = (cache_fd >= 0) ? "iiall" : "set_prime";

    run_warmup(desc, &timer, cache_fd, prime_stubs, (size_t)prime_n, warmup, train_reps, scenario_rounds);
    collect_case(desc, &timer, cache_fd, prime_stubs, (size_t)prime_n, samples, train_reps, scenario_rounds, &res);

    if (csv_mode) {
        print_csv(desc, &timer, timer_request, prepare_mode, prime_stubs, (size_t)prime_n,
                  samples, warmup, train_reps, scenario_rounds, &res);
    } else {
        print_pretty(desc, &timer, timer_request, prepare_mode, prime_stubs, (size_t)prime_n,
                     samples, warmup, train_reps, scenario_rounds, &res);
    }

    if (cache_fd >= 0)
        close(cache_fd);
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
