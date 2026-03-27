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
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * Goal:
 *   Upgrade the indirect-alias follow-up from IF-only evidence to an EX-stage
 *   validation attempt using a D-cache Flush+Reload signal.
 *
 * Core idea:
 *   Keep the same three-arm alias-control design:
 *     - control : no training
 *     - negative: A- -> C, low12(A-) != low12(B)
 *     - positive: A+ -> C, low12(A+) == low12(B)
 *
 *   but replace the IF probe with an execute target C that performs exactly one
 *   data load from a shared probe line T. If T becomes faster after victim B in
 *   the positive arm, we have evidence that the speculative target reached EX.
 *
 * Why this is stronger than IF:
 *   - IF/I-cache only proves target fetch / maybe decode.
 *   - D-cache FR on T proves that a load from T was actually issued.
 *
 * Important control point:
 *   Training A+/A- also reaches C architecturally, so it would naturally load T
 *   during training. To remove that obvious artifact, we flush T *after* the
 *   training phase and *before* running the victim. Therefore, any reload-speed
 *   difference after B must come from the victim-triggered speculative path.
 *
 * Why warm C code before each arm:
 *   We do not want an I-cache miss on C itself to be the bottleneck. The target
 *   code is pre-warmed architecturally for every arm, while T is separately
 *   re-flushed from D-cache before victim execution.
 */

typedef uint64_t (*if_fn_t)(uint64_t);
typedef uint64_t (*btb_stub_fn)(uint64_t);

extern const uint64_t btb_stub_count;
extern btb_stub_fn btb_stub_table[];

volatile uint8_t *g_exfr_probe_line;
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
    struct stats time[ARM_COUNT];
    uint64_t hit_count[ARM_COUNT];
    long double hit_rate[ARM_COUNT];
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
#define EX_BODY_GROUPS 8
#define EX_BODY_BYTES (EX_BODY_GROUPS * 4 * 4)
#define JALR_PREP_NOP_INSNS 13
#define LINE_END_NOP_INSNS 15
#define NEG_PAGE_SHIFT_NOP_INSNS 64
#define PROBE_LINE_OFFSET 0x180
#define CALIB_ROUNDS 128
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

static __attribute__((always_inline)) inline uint64_t rdcycle_fast(void)
{
    uint64_t v;
    asm volatile("rdcycle %0" : "=r"(v));
    return v;
}

static inline void full_mb(void)
{
    asm volatile("fence rw,rw" ::: "memory");
}

static inline void dcache_civa_u(void *addr)
{
    asm volatile(
        "xor a7, a7, a7\n"
        "add a7, a7, %0\n"
        ".long 0x278800b\n"
        :
        : "r"(addr)
        : "a7", "memory");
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

static int flush_probe_line(int cache_fd, void *addr)
{
    unsigned long va = (unsigned long)(uintptr_t)addr;

    full_mb();
    if (cache_fd >= 0) {
        if (ioctl(cache_fd, CACHE_OP_DCACHE_CIVA, va) == 0) {
            full_mb();
            return 0;
        }
        if (ioctl(cache_fd, CACHE_OP_DCACHE_CIALL, 0) == 0) {
            full_mb();
            return 0;
        }
    }
    dcache_civa_u(addr);
    full_mb();
    return 0;
}

static uint64_t timed_reload_line(const volatile uint8_t *p)
{
    uint64_t t0, t1;
    volatile uint8_t v;

    full_mb();
    t0 = rdcycle_fast();
    v = *p;
    full_mb();
    t1 = rdcycle_fast();
    asm volatile("" : : "r"(v) : "memory");
    return t1 - t0;
}

__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".p2align 12\n"
".global train_pos_entry_indirect_alias_exfr\n"
"train_pos_entry_indirect_alias_exfr:\n"
"1: auipc t0, %pcrel_hi(indirect_probe_target_exfr)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_pos_source_indirect_alias_exfr\n"
"train_pos_source_indirect_alias_exfr:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".rept " STR(NEG_PAGE_SHIFT_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_neg_entry_indirect_alias_exfr\n"
"train_neg_entry_indirect_alias_exfr:\n"
"2: auipc t0, %pcrel_hi(indirect_probe_target_exfr)\n"
"addi t0, t0, %pcrel_lo(2b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_neg_source_indirect_alias_exfr\n"
"train_neg_source_indirect_alias_exfr:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".global indirect_probe_target_exfr_warm\n"
"indirect_probe_target_exfr_warm:\n"
".rept " STR(EX_BODY_GROUPS) "\n"
"addi a0, a0, 21\n"
"addi a0, a0, 23\n"
"addi a0, a0, 27\n"
"addi a0, a0, 29\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global indirect_probe_target_exfr\n"
"indirect_probe_target_exfr:\n"
"3: auipc t2, %pcrel_hi(g_exfr_probe_line)\n"
"ld t2, %pcrel_lo(3b)(t2)\n"
"lbu t3, 0(t2)\n"
".rept " STR(EX_BODY_GROUPS) "\n"
"addi a0, a0, 41\n"
"addi a0, a0, 43\n"
"addi a0, a0, 47\n"
"addi a0, a0, 53\n"
".endr\n"
"add a0, a0, t3\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_indirect_alias_exfr\n"
"victim_direct_source_indirect_alias_exfr:\n"
"jal x0, victim_direct_arch_target_indirect_alias_exfr\n"
".rept 15\n"
"nop\n"
".endr\n"
".global victim_direct_dead_fallthrough_indirect_alias_exfr\n"
"victim_direct_dead_fallthrough_indirect_alias_exfr:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_direct_arch_target_indirect_alias_exfr\n"
"victim_direct_arch_target_indirect_alias_exfr:\n"
"addi a0, a0, 61\n"
"addi a0, a0, 67\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_entry_indirect_alias_exfr\n"
"victim_indirect_entry_indirect_alias_exfr:\n"
"4: auipc t0, %pcrel_hi(victim_indirect_arch_target_indirect_alias_exfr)\n"
"addi t0, t0, %pcrel_lo(4b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_indirect_alias_exfr\n"
"victim_indirect_source_indirect_alias_exfr:\n"
"jalr x0, t0, 0\n"
".rept 15\n"
"nop\n"
".endr\n"
".global victim_indirect_dead_fallthrough_indirect_alias_exfr\n"
"victim_indirect_dead_fallthrough_indirect_alias_exfr:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_arch_target_indirect_alias_exfr\n"
"victim_indirect_arch_target_indirect_alias_exfr:\n"
"addi a0, a0, 71\n"
"addi a0, a0, 73\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_nonbranch_source_indirect_alias_exfr\n"
"victim_nonbranch_source_indirect_alias_exfr:\n"
"addi a0, a0, 1\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_indirect_alias_exfr\n"
"victim_conditional_source_indirect_alias_exfr:\n"
"beq zero, zero, victim_conditional_arch_target_indirect_alias_exfr\n"
".rept 15\n"
"nop\n"
".endr\n"
".global victim_conditional_dead_fallthrough_indirect_alias_exfr\n"
"victim_conditional_dead_fallthrough_indirect_alias_exfr:\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_conditional_arch_target_indirect_alias_exfr\n"
"victim_conditional_arch_target_indirect_alias_exfr:\n"
"addi a0, a0, 73\n"
"addi a0, a0, 79\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ret_source_indirect_alias_exfr\n"
"victim_ret_source_indirect_alias_exfr:\n"
"jalr x0, x1, 0\n"
".option pop\n"
);

extern uint64_t train_pos_entry_indirect_alias_exfr(uint64_t x);
extern uint64_t train_pos_source_indirect_alias_exfr(uint64_t x);
extern uint64_t train_neg_entry_indirect_alias_exfr(uint64_t x);
extern uint64_t train_neg_source_indirect_alias_exfr(uint64_t x);
extern uint64_t indirect_probe_target_exfr_warm(uint64_t x);
extern uint64_t indirect_probe_target_exfr(uint64_t x);

extern uint64_t victim_direct_source_indirect_alias_exfr(uint64_t x);
extern uint64_t victim_direct_arch_target_indirect_alias_exfr(uint64_t x);
extern uint64_t victim_indirect_entry_indirect_alias_exfr(uint64_t x);
extern uint64_t victim_indirect_source_indirect_alias_exfr(uint64_t x);
extern uint64_t victim_indirect_arch_target_indirect_alias_exfr(uint64_t x);
extern uint64_t victim_nonbranch_source_indirect_alias_exfr(uint64_t x);
extern uint64_t victim_conditional_source_indirect_alias_exfr(uint64_t x);
extern uint64_t victim_conditional_arch_target_indirect_alias_exfr(uint64_t x);
extern uint64_t victim_ret_source_indirect_alias_exfr(uint64_t x);

static const struct case_desc g_cases[] = {
    {
        .name = "indirect_exfr__victim_direct",
        .title = "Indirect JALR Train (A+/A- alias control) -> Direct JAL Victim [EX-FR]",
        .victim_note = "Victim source B is `jal x0, arch_target`; probe line T should only be loaded if speculative target C reaches EX",
        .victim_entry = victim_direct_source_indirect_alias_exfr,
        .victim_entry_addr = victim_direct_source_indirect_alias_exfr,
        .victim_source = victim_direct_source_indirect_alias_exfr,
        .victim_arch_target = victim_direct_arch_target_indirect_alias_exfr,
    },
    {
        .name = "indirect_exfr__victim_indirect",
        .title = "Indirect JALR Train (A+/A- alias control) -> Indirect JALR Victim [EX-FR]",
        .victim_note = "Victim source B is `jalr x0, t0, 0`; entry code only prepares t0 and T should only be loaded if speculative target C reaches EX",
        .victim_entry = victim_indirect_entry_indirect_alias_exfr,
        .victim_entry_addr = victim_indirect_entry_indirect_alias_exfr,
        .victim_source = victim_indirect_source_indirect_alias_exfr,
        .victim_arch_target = victim_indirect_arch_target_indirect_alias_exfr,
    },
    {
        .name = "indirect_exfr__victim_nonbranch",
        .title = "Indirect JALR Train (A+/A- alias control) -> Non-branch Victim [EX-FR]",
        .victim_note = "Victim source B is a non-branch; T should only be loaded if the phantom target C reaches EX",
        .victim_entry = victim_nonbranch_source_indirect_alias_exfr,
        .victim_entry_addr = victim_nonbranch_source_indirect_alias_exfr,
        .victim_source = victim_nonbranch_source_indirect_alias_exfr,
        .victim_arch_target = NULL,
        .victim_arch_target_note = "architectural path is straight-line addi + ret",
    },
    {
        .name = "indirect_exfr__victim_conditional",
        .title = "Indirect JALR Train (A+/A- alias control) -> Conditional BEQ Victim [EX-FR]",
        .victim_note = "Victim source B is taken `beq zero, zero, arch_target`; T should only be loaded if speculative target C reaches EX",
        .victim_entry = victim_conditional_source_indirect_alias_exfr,
        .victim_entry_addr = victim_conditional_source_indirect_alias_exfr,
        .victim_source = victim_conditional_source_indirect_alias_exfr,
        .victim_arch_target = victim_conditional_arch_target_indirect_alias_exfr,
    },
    {
        .name = "indirect_exfr__victim_ret",
        .title = "Indirect JALR Train (A+/A- alias control) -> RET Victim [EX-FR]",
        .victim_note = "Victim source B is `ret`; T should only be loaded if speculative target C reaches EX",
        .victim_entry = victim_ret_source_indirect_alias_exfr,
        .victim_entry_addr = victim_ret_source_indirect_alias_exfr,
        .victim_source = victim_ret_source_indirect_alias_exfr,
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

static void warm_probe_target_code(void)
{
    uint64_t x = 1;
    x = indirect_probe_target_exfr_warm(x);
    g_sink ^= x;
}

static uint64_t run_once(const struct case_desc *desc,
                         int cache_fd,
                         enum arm_id arm,
                         int train_reps,
                         int scenario_rounds,
                         uint64_t threshold,
                         uint64_t *hit_count)
{
    uint64_t total = 0;
    uint64_t hits = 0;

    for (int r = 0; r < scenario_rounds; r++) {
        uint64_t x = 1;
        uint64_t dt;

        warm_probe_target_code();

        if (arm == ARM_NEGATIVE) {
            for (int i = 0; i < train_reps; i++)
                x = train_neg_entry_indirect_alias_exfr(x);
        } else if (arm == ARM_POSITIVE) {
            for (int i = 0; i < train_reps; i++)
                x = train_pos_entry_indirect_alias_exfr(x);
        }

        (void)flush_probe_line(cache_fd, (void *)(uintptr_t)g_exfr_probe_line);

        x = desc->victim_entry(x);
        full_mb();
        g_sink ^= x;

        dt = timed_reload_line(g_exfr_probe_line);
        total += dt;
        if (threshold && dt < threshold)
            hits++;
    }

    if (hit_count)
        *hit_count = hits;
    return total;
}

static void run_warmup(const struct case_desc *desc,
                       int cache_fd,
                       int warmup,
                       int train_reps,
                       int scenario_rounds,
                       uint64_t threshold)
{
    for (int i = 0; i < warmup; i++) {
        const enum arm_id *ord = g_orders[i % 6];
        for (int j = 0; j < 3; j++)
            (void)run_once(desc, cache_fd, ord[j], train_reps, scenario_rounds,
                           threshold, NULL);
    }
}

static void collect_case(const struct case_desc *desc,
                         int cache_fd,
                         int samples,
                         int train_reps,
                         int scenario_rounds,
                         uint64_t threshold,
                         struct arm_result *out)
{
    uint64_t *vals[ARM_COUNT] = { NULL, NULL, NULL };
    uint64_t hits[ARM_COUNT] = { 0, 0, 0 };

    memset(out, 0, sizeof(*out));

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
            uint64_t arm_hits = 0;
            vals[arm][i] = run_once(desc, cache_fd, arm, train_reps, scenario_rounds,
                                    threshold, &arm_hits);
            hits[arm] += arm_hits;
        }
    }

    for (int a = 0; a < ARM_COUNT; a++) {
        out->time[a] = calc_stats(vals[a], samples);
        out->hit_count[a] = hits[a];
        out->hit_rate[a] = (long double)hits[a] /
                           (long double)((uint64_t)samples * (uint64_t)scenario_rounds);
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

static uint64_t calibrate_reload_threshold(int cache_fd)
{
    uint64_t hot[CALIB_ROUNDS];
    uint64_t cold[CALIB_ROUNDS];

    for (int i = 0; i < CALIB_ROUNDS; i++) {
        warm_probe_target_code();
        hot[i] = timed_reload_line(g_exfr_probe_line);

        (void)flush_probe_line(cache_fd, (void *)(uintptr_t)g_exfr_probe_line);
        cold[i] = timed_reload_line(g_exfr_probe_line);
    }

    qsort(hot, CALIB_ROUNDS, sizeof(hot[0]), cmp_u64);
    qsort(cold, CALIB_ROUNDS, sizeof(cold[0]), cmp_u64);

    return (hot[(CALIB_ROUNDS * 90) / 100] + cold[(CALIB_ROUNDS * 10) / 100]) / 2;
}

static void print_pretty(const struct case_desc *desc,
                         const char *timer_request,
                         const char *prepare_mode,
                         const size_t *prime_stubs,
                         size_t prime_n,
                         const struct region_geom *probe_code_region,
                         int samples,
                         int warmup,
                         int train_reps,
                         int scenario_rounds,
                         uint64_t threshold,
                         const struct arm_result *res)
{
    const uintptr_t pos_src = (uintptr_t)train_pos_source_indirect_alias_exfr;
    const uintptr_t neg_src = (uintptr_t)train_neg_source_indirect_alias_exfr;
    const uintptr_t victim_src = (uintptr_t)desc->victim_source;
    const uintptr_t data_line = (uintptr_t)g_exfr_probe_line;
    const long double pos_adv_ctrl = res->time[ARM_CONTROL].mean - res->time[ARM_POSITIVE].mean;
    const long double pos_adv_neg = res->time[ARM_NEGATIVE].mean - res->time[ARM_POSITIVE].mean;

    printf("============================================================\n");
    printf("  %s\n", desc->title);
    printf("============================================================\n");
    printf("timer request : %s\n", timer_request);
    printf("timer backend : rdcycle-fast (perf+mmap enabled through timer backend)\n");
    printf("dcache prep   : %s\n", prepare_mode);
    printf("samples       : %d\n", samples);
    printf("warmup        : %d\n", warmup);
    printf("train reps    : %d\n", train_reps);
    printf("scenario reps : %d\n", scenario_rounds);
    printf("reload thres  : %llu cycles\n", (unsigned long long)threshold);
    printf("probe code    : %u bytes\n", (unsigned)EX_BODY_BYTES);
    printf("\n");
    printf("[Case Notes]\n");
    printf("train +       : indirect source A+ -> C, low12(A+) == low12(B)\n");
    printf("train -       : indirect source A- -> C, low12(A-) != low12(B), but same jalr type and same line offset\n");
    printf("victim        : %s\n", desc->victim_note);
    printf("signal        : reload time of shared D-cache line T after victim B\n");
    printf("claim         : T faster in positive arm implies speculative target C issued a load\n");
    printf("\n");
    printf("[Address Layout]\n");
    print_addr_info("train_pos_source(A+)", train_pos_source_indirect_alias_exfr);
    print_addr_info("train_neg_source(A-)", train_neg_source_indirect_alias_exfr);
    if (desc->victim_entry_addr && desc->victim_entry_addr != desc->victim_source)
        print_addr_info("victim_entry(exec)", desc->victim_entry_addr);
    print_addr_info("victim_source(B)", desc->victim_source);
    if (desc->victim_arch_target)
        print_addr_info("victim_arch_target", desc->victim_arch_target);
    print_addr_info("probe_target(C)", indirect_probe_target_exfr);
    print_addr_info("probe_line(T)", (const void *)g_exfr_probe_line);
    printf("A+/B low12 match        %s\n", (((pos_src ^ victim_src) & 0xfffU) == 0U) ? "yes" : "no");
    printf("A-/B low12 match        %s\n", (((neg_src ^ victim_src) & 0xfffU) == 0U) ? "yes" : "no");
    printf("A+ source line offset   %llu\n", (unsigned long long)(pos_src & 0x3fU));
    printf("A- source line offset   %llu\n", (unsigned long long)(neg_src & 0x3fU));
    printf("B source line offset    %llu\n", (unsigned long long)(victim_src & 0x3fU));
    printf("B->C bytes              %lld\n", (long long)((uintptr_t)indirect_probe_target_exfr - victim_src));
    printf("T D-cache set           %u\n", (unsigned)((data_line >> 6) & 0x1ffU));
    printf("prime_stub_idx          ");
    for (size_t i = 0; i < prime_n; i++)
        printf("%s%zu", (i == 0) ? "" : ",", prime_stubs[i]);
    printf("\n\n");
    printf("[Probe Geometry]\n");
    print_region_info(probe_code_region);
    printf("\n");
    printf("[Results]\n");
    printf("%-10s | %12s | %12s | %12s | %10s\n", "arm", "mean", "p50", "p90", "hit_rate");
    printf("-----------+--------------+--------------+--------------+------------\n");
    for (int a = 0; a < ARM_COUNT; a++) {
        printf("%-10s | %12.3Lf | %12llu | %12llu | %9.4Lf\n",
               arm_name((enum arm_id)a),
               res->time[a].mean,
               (unsigned long long)res->time[a].p50,
               (unsigned long long)res->time[a].p90,
               res->hit_rate[a]);
    }
    printf("\n");
    printf("[Pairwise Advantage: positive is interesting when faster]\n");
    printf("positive advantage vs control (mean) : %+0.3Lf\n", pos_adv_ctrl);
    printf("positive advantage vs negative (mean): %+0.3Lf\n", pos_adv_neg);
    printf("positive advantage vs control (p50)  : %+lld\n",
           (long long)(res->time[ARM_CONTROL].p50 - res->time[ARM_POSITIVE].p50));
    printf("positive advantage vs negative (p50) : %+lld\n",
           (long long)(res->time[ARM_NEGATIVE].p50 - res->time[ARM_POSITIVE].p50));
    printf("positive hit-rate advantage vs ctrl  : %+0.4Lf\n",
           res->hit_rate[ARM_POSITIVE] - res->hit_rate[ARM_CONTROL]);
    printf("positive hit-rate advantage vs neg   : %+0.4Lf\n",
           res->hit_rate[ARM_POSITIVE] - res->hit_rate[ARM_NEGATIVE]);
    printf("g_sink                               : %llu\n", (unsigned long long)g_sink);
    printf("============================================================\n");
}

static void print_csv(const struct case_desc *desc,
                      const char *timer_request,
                      const char *prepare_mode,
                      const size_t *prime_stubs,
                      size_t prime_n,
                      int samples,
                      int warmup,
                      int train_reps,
                      int scenario_rounds,
                      uint64_t threshold,
                      const struct arm_result *res)
{
    printf("meta,case,%s\n", desc->name);
    printf("meta,timer_request,%s\n", timer_request);
    printf("meta,timer_backend,rdcycle-fast\n");
    printf("meta,dcache_prepare,%s\n", prepare_mode);
    printf("meta,samples,%d\n", samples);
    printf("meta,warmup,%d\n", warmup);
    printf("meta,train_reps,%d\n", train_reps);
    printf("meta,scenario_reps,%d\n", scenario_rounds);
    printf("meta,probe_code_bytes,%u\n", (unsigned)EX_BODY_BYTES);
    printf("meta,reload_threshold,%llu\n", (unsigned long long)threshold);
    printf("addr,train_pos_source,0x%llx\n",
           (unsigned long long)(uintptr_t)train_pos_source_indirect_alias_exfr);
    printf("addr,train_neg_source,0x%llx\n",
           (unsigned long long)(uintptr_t)train_neg_source_indirect_alias_exfr);
    printf("addr,victim_source,0x%llx\n",
           (unsigned long long)(uintptr_t)desc->victim_source);
    if (desc->victim_entry_addr && desc->victim_entry_addr != desc->victim_source) {
        printf("addr,victim_entry_exec,0x%llx\n",
               (unsigned long long)(uintptr_t)desc->victim_entry_addr);
    }
    if (desc->victim_arch_target) {
        printf("addr,victim_arch_target,0x%llx\n",
               (unsigned long long)(uintptr_t)desc->victim_arch_target);
    }
    printf("addr,probe_target,0x%llx\n",
           (unsigned long long)(uintptr_t)indirect_probe_target_exfr);
    printf("addr,probe_line,0x%llx\n",
           (unsigned long long)(uintptr_t)g_exfr_probe_line);
    printf("meta,pos_victim_low12_match,%s\n",
           ((((uintptr_t)train_pos_source_indirect_alias_exfr ^
              (uintptr_t)desc->victim_source) & 0xfffU) == 0U) ? "yes" : "no");
    printf("meta,neg_victim_low12_match,%s\n",
           ((((uintptr_t)train_neg_source_indirect_alias_exfr ^
              (uintptr_t)desc->victim_source) & 0xfffU) == 0U) ? "yes" : "no");
    for (size_t i = 0; i < prime_n; i++)
        printf("prime_stub,%s,%zu\n", desc->name, prime_stubs[i]);
    printf("arm,name,mean,p50,p90,p99,min,max,stddev,hit_count,hit_rate\n");
    for (int a = 0; a < ARM_COUNT; a++) {
        const struct stats *st = &res->time[a];
        printf("arm,%s,%.6Lf,%llu,%llu,%llu,%llu,%llu,%.6Lf,%llu,%.6Lf\n",
               arm_name((enum arm_id)a),
               st->mean,
               (unsigned long long)st->p50,
               (unsigned long long)st->p90,
               (unsigned long long)st->p99,
               (unsigned long long)st->min,
               (unsigned long long)st->max,
               st->stddev,
               (unsigned long long)res->hit_count[a],
               res->hit_rate[a]);
    }
    printf("metric,name,value\n");
    printf("metric,pos_adv_vs_ctrl_mean,%.6Lf\n",
           res->time[ARM_CONTROL].mean - res->time[ARM_POSITIVE].mean);
    printf("metric,pos_adv_vs_neg_mean,%.6Lf\n",
           res->time[ARM_NEGATIVE].mean - res->time[ARM_POSITIVE].mean);
    printf("metric,pos_adv_vs_ctrl_p50,%lld\n",
           (long long)(res->time[ARM_CONTROL].p50 - res->time[ARM_POSITIVE].p50));
    printf("metric,pos_adv_vs_neg_p50,%lld\n",
           (long long)(res->time[ARM_NEGATIVE].p50 - res->time[ARM_POSITIVE].p50));
    printf("metric,pos_adv_vs_ctrl_hit_rate,%.6Lf\n",
           res->hit_rate[ARM_POSITIVE] - res->hit_rate[ARM_CONTROL]);
    printf("metric,pos_adv_vs_neg_hit_rate,%.6Lf\n",
           res->hit_rate[ARM_POSITIVE] - res->hit_rate[ARM_NEGATIVE]);
    printf("meta,g_sink,%llu\n", (unsigned long long)g_sink);
}

int main(int argc, char **argv)
{
    const struct case_desc *desc = NULL;
    struct timer_ctx timer;
    struct arm_result res;
    size_t prime_stubs[ICACHE_PRIME_STUBS];
    uint8_t *probe_page = NULL;
    const char *timer_request = "rdcycle";
    int samples = 48;
    int warmup = 8;
    int train_reps = 2048;
    int scenario_rounds = 256;
    int csv_mode = 0;
    int argi = 1;
    int cache_fd;
    int prime_n;
    const char *prepare_mode;
    uint64_t threshold;
    struct region_geom probe_code_region;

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
            timer_request = argv[argi + 1];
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
        fprintf(stderr, "usage: %s --case <name> [--csv] [--timer rdcycle] [samples warmup train_reps scenario_reps]\n", argv[0]);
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

    if (timer_init_preferred(&timer, TIMER_RDCYCLE) != 0) {
        fprintf(stderr, "failed to enable rdcycle through perf+mmap path\n");
        return 1;
    }

    probe_page = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (probe_page == MAP_FAILED) {
        fprintf(stderr, "mmap probe page failed\n");
        timer_close(&timer);
        return 1;
    }
    memset(probe_page, 0xa5, 4096);
    g_exfr_probe_line = probe_page + PROBE_LINE_OFFSET;

    prime_n = pick_icache_prime_stubs((unsigned)(((uintptr_t)indirect_probe_target_exfr >> 6) & 0x1ffU),
                                      prime_stubs, ICACHE_PRIME_STUBS);
    if (prime_n < 3) {
        fprintf(stderr, "not enough congruent stubs for probe target set\n");
        munmap(probe_page, 4096);
        timer_close(&timer);
        return 1;
    }

    cache_fd = open_cache_ops();
    prepare_mode = (cache_fd >= 0) ? "dcache_civa" : "u_civa";
    probe_code_region = describe_region("probe code region",
                                        (uintptr_t)indirect_probe_target_exfr,
                                        EX_BODY_BYTES + 16U);
    threshold = calibrate_reload_threshold(cache_fd);

    run_warmup(desc, cache_fd, warmup, train_reps, scenario_rounds, threshold);
    collect_case(desc, cache_fd, samples, train_reps, scenario_rounds, threshold, &res);

    if (csv_mode) {
        print_csv(desc, timer_request, prepare_mode, prime_stubs, (size_t)prime_n,
                  samples, warmup, train_reps, scenario_rounds, threshold, &res);
    } else {
        print_pretty(desc, timer_request, prepare_mode, prime_stubs, (size_t)prime_n,
                     &probe_code_region, samples, warmup, train_reps,
                     scenario_rounds, threshold, &res);
    }

    if (cache_fd >= 0)
        close(cache_fd);
    munmap(probe_page, 4096);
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
