#define _GNU_SOURCE

#include "cache_ops_abi.h"
#include "timer_backend.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/perf_event.h>
#include <math.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * Goal:
 *   Recreate the Figure-5A style IF check from the Phantom paper on RISC-V.
 *   We train a direct jump A->C, then immediately execute a non-branch victim B.
 *   If the front-end reuses the trained branch-source semantics before decode,
 *   it may transiently fetch the mirror target C', warming the I-cache at C'.
 *
 * Why I-cache instead of D-cache:
 *   This stage aims at IF-only evidence. Decoder-detectable mismatches may stop
 *   before EX, so I-cache timing is the right first observation channel.
 *
 * Why not rely on perf counters first:
 *   On this board, the most stable portable signal we already verified is timing
 *   of the probe block itself. PMU-based I-cache events can be added later as a
 *   complementary channel, but they should not replace the primary C' timing test
 *   until we confirm the exact event semantics on C910.
 *
 * Why the probe target is intentionally long:
 *   A short target that fits in one tiny fetch window often produces a delta too
 *   small for rdtime-level timing. A longer target spans multiple 64B I-cache
 *   lines, so a warm-vs-cold difference becomes easier to measure.
 *
 * What the control and attack paths mean:
 *   - control: cold C', run B, then time C'
 *   - attack : train A->C many times, cold C', run B, then time C'
 *   If attack makes C' cheaper than control, we have IF-side evidence that A's
 *   training affected B's front-end behavior.
 *
 * Main pipeline:
 *   (1) pin execution and initialize timer / cache-ops path
 *   (2) print exact addresses plus A->C and B->C' relative offsets
 *   (3) cold the target I-cache state (IALL first, same-set prime fallback)
 *   (4) compare control vs attack distributions
 *   (5) print stable CSV / readable summaries for firmware A/B comparison
 */

typedef uint64_t (*btb_stub_fn)(uint64_t);
typedef uint64_t (*target_fn_t)(uint64_t);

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

struct case_result {
    const char *name;
    struct stats control;
    struct stats attack;
};

enum perf_metric_id {
    PERF_METRIC_CPU_CYCLES = 0,
    PERF_METRIC_INSTRUCTIONS,
    PERF_METRIC_BRANCHES,
    PERF_METRIC_BRANCH_MISSES,
    PERF_METRIC_L1I_READS,
    PERF_METRIC_L1I_READ_MISSES,
    PERF_METRIC_COUNT,
};

struct perf_sample {
    uint64_t values[PERF_METRIC_COUNT];
};

struct perf_probe_ctx {
    int fd[PERF_METRIC_COUNT];
    int available[PERF_METRIC_COUNT];
    int available_count;
};

struct perf_case_result {
    int available[PERF_METRIC_COUNT];
    struct stats control[PERF_METRIC_COUNT];
    struct stats attack[PERF_METRIC_COUNT];
};

struct region_geom {
    const char *name;
    uintptr_t start;
    uintptr_t end;
    uintptr_t line_base;
    size_t bytes;
    unsigned first_set;
    unsigned last_set;
    unsigned pkt_idx;
    unsigned offset;
    unsigned line_count;
};

/*
 * These stubs are not for BTB eviction-set reverse engineering.
 * They are only a fallback way to push the probe target's I-cache set out when
 * `/dev/cache_ops` is unavailable and we cannot issue ICACHE.IALL directly.
 *
 * Why 6 stubs even though L1I is 2-way:
 *   The associativity tells us the steady-state capacity of one set, but not the
 *   current replacement position, linefill history, or whether adjacent frontend
 *   activity already occupies one way. Using >2 congruent stubs gives margin so
 *   the fallback colding path is robust even when FIFO state is unknown.
 */
#define ICACHE_PRIME_STUBS 6

/*
 * Layout constants for the Figure-5A style A/B/C/C' experiment.
 *
 * train_direct_site      : A
 * train_direct_target    : C
 * victim_nonbranch_site  : B
 * victim_mirror_target   : C'
 *
 * We force A->C and B->C' to use the same relative offset (256B) and place A/B
 * on 4KB boundaries so their lower 12 bits match. This mirrors the paper's
 * layout idea without depending on full BTB reverse engineering yet.
 *
 * Why page alignment / "page edge":
 *   The Phantom paper keeps the training and victim sources at the same page
 *   offset so the easily controlled low virtual-address bits match. That is the
 *   natural first approximation for frontend predictor indexing, and it also
 *   removes ambiguity from mixed fetch-block placement when we compare A/B.
 */
#define TRAIN_TO_TARGET_BYTES 256
#define TRAIN_PAD_INSNS 63
#define VICTIM_NOP_INSNS 5
#define VICTIM_PAD_INSNS 58
#define PROBE_BODY_GROUPS 16
#define PROBE_BODY_INSNS (PROBE_BODY_GROUPS * 4)
#define PROBE_BODY_BYTES (PROBE_BODY_INSNS * 4)

#define STR1(x) #x
#define STR(x) STR1(x)

/*
 * Inline assembly notes answering the earlier review questions:
 * - `.text` selects the executable code section. In a normal ELF binary, the
 *   relevant loadable sections are typically `.text` (execute-only / RX code),
 *   `.rodata` (read-only constants), `.data` (initialized writable data), and
 *   `.bss` (zero-initialized writable data). Branch/predictor experiments need
 *   code addresses, so we place A/B/C/C' explicitly in `.text`.
 * - leading `.` directives are assembler directives, not CPU instructions.
 * - `.option push` / `.option pop` save and restore assembler-option state.
 * - `.option norvc` disables compressed 16-bit instructions so every insn here
 *   is 4 bytes; otherwise our carefully chosen A->C and B->C' byte offsets would
 *   drift and the mirror layout would stop being exact.
 * - `.p2align 12` means align to 2^12 = 4096 bytes. We do this for A and B so
 *   their low 12 address bits match, which is the natural first guess for BTB
 *   indexing on this platform class.
 * - `x0` is the architectural zero register. `jal x0, target` is therefore an
 *   unconditional direct jump that does not save a return address; it is the
 *   RISC-V equivalent of `jmp target`.
 * - C and C' live at different addresses. That address difference is what makes
 *   this an I-cache observation. The code bytes do not need different semantics,
 *   but we still use different immediates to make disassembly easier to read.
 */
__asm__(
".text\n"
".option push\n"
".option norvc\n"
".p2align 12\n"
".global train_direct_site\n"
"train_direct_site:\n"
"jal x0, train_direct_target\n"
".rept " STR(TRAIN_PAD_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_target\n"
"train_direct_target:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 11\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_nonbranch_site\n"
"victim_nonbranch_site:\n"
".rept " STR(VICTIM_NOP_INSNS) "\n"
"nop\n"
".endr\n"
"ret\n"
".rept " STR(VICTIM_PAD_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_mirror_target\n"
"victim_mirror_target:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 23\n"
"addi a0, a0, 29\n"
"addi a0, a0, 31\n"
"addi a0, a0, 37\n"
".endr\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_direct_site(uint64_t x);
extern uint64_t train_direct_target(uint64_t x);
extern uint64_t victim_nonbranch_site(uint64_t x);
extern uint64_t victim_mirror_target(uint64_t x);

static int cmp_u64(const void *a, const void *b)
{
    const uint64_t va = *(const uint64_t *)a;
    const uint64_t vb = *(const uint64_t *)b;

    if (va < vb)
        return -1;
    if (va > vb)
        return 1;
    return 0;
}

static struct stats calc_stats(uint64_t *arr, int n)
{
    struct stats st;
    long double sum = 0.0L;
    long double var = 0.0L;

    st.min = UINT64_MAX;
    st.max = 0;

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

    var /= (long double)n;
    st.stddev = sqrtl(var);

    qsort(arr, (size_t)n, sizeof(arr[0]), cmp_u64);
    st.p50 = arr[n / 2];
    st.p90 = arr[(n * 90) / 100];
    st.p99 = arr[(n * 99) / 100];

    return st;
}

static const char *perf_metric_name(enum perf_metric_id metric)
{
    switch (metric) {
    case PERF_METRIC_CPU_CYCLES:
        return "cpu_cycles";
    case PERF_METRIC_INSTRUCTIONS:
        return "instructions";
    case PERF_METRIC_BRANCHES:
        return "branches";
    case PERF_METRIC_BRANCH_MISSES:
        return "branch_misses";
    case PERF_METRIC_L1I_READS:
        return "l1i_read_access";
    case PERF_METRIC_L1I_READ_MISSES:
        return "l1i_read_miss";
    case PERF_METRIC_COUNT:
    default:
        return "unknown";
    }
}

static uint64_t sanitize_perf_counter_value(uint64_t raw)
{
    /*
     * On this C910 board, direct perf_event_open reads set bit 63 while the low
     * bits still carry the useful count. `perf stat` hides this quirk, but our
     * in-process reads must clear that flag explicitly or the aggregates become
     * dominated by fake 2^63-sized values.
     */
    return raw & ~(1ull << 63);
}

static long perf_event_open_local(struct perf_event_attr *attr)
{
    return syscall(SYS_perf_event_open, attr, 0, -1, -1, 0);
}

static int open_perf_hw_counter(uint64_t config)
{
    struct perf_event_attr attr;

    memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = PERF_TYPE_HARDWARE;
    attr.config = config;
    attr.disabled = 1;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;
    attr.exclude_idle = 1;

    return (int)perf_event_open_local(&attr);
}

static int open_perf_hw_cache_counter(uint64_t cache_id, uint64_t op_id, uint64_t result_id)
{
    struct perf_event_attr attr;

    memset(&attr, 0, sizeof(attr));
    attr.size = sizeof(attr);
    attr.type = PERF_TYPE_HW_CACHE;
    attr.config = cache_id | (op_id << 8) | (result_id << 16);
    attr.disabled = 1;
    attr.exclude_kernel = 1;
    attr.exclude_hv = 1;
    attr.exclude_idle = 1;

    return (int)perf_event_open_local(&attr);
}

static int open_perf_metric_fd(enum perf_metric_id metric)
{
    switch (metric) {
    case PERF_METRIC_CPU_CYCLES:
        return open_perf_hw_counter(PERF_COUNT_HW_CPU_CYCLES);
    case PERF_METRIC_INSTRUCTIONS:
        return open_perf_hw_counter(PERF_COUNT_HW_INSTRUCTIONS);
    case PERF_METRIC_BRANCHES:
        return open_perf_hw_counter(PERF_COUNT_HW_BRANCH_INSTRUCTIONS);
    case PERF_METRIC_BRANCH_MISSES:
        return open_perf_hw_counter(PERF_COUNT_HW_BRANCH_MISSES);
    case PERF_METRIC_L1I_READS:
        return open_perf_hw_cache_counter(PERF_COUNT_HW_CACHE_L1I,
                                          PERF_COUNT_HW_CACHE_OP_READ,
                                          PERF_COUNT_HW_CACHE_RESULT_ACCESS);
    case PERF_METRIC_L1I_READ_MISSES:
        return open_perf_hw_cache_counter(PERF_COUNT_HW_CACHE_L1I,
                                          PERF_COUNT_HW_CACHE_OP_READ,
                                          PERF_COUNT_HW_CACHE_RESULT_MISS);
    case PERF_METRIC_COUNT:
    default:
        return -1;
    }
}

static void perf_probe_init(struct perf_probe_ctx *ctx)
{
    if (!ctx)
        return;

    memset(ctx, 0, sizeof(*ctx));
    for (int i = 0; i < PERF_METRIC_COUNT; i++)
        ctx->fd[i] = -1;

    for (int i = 0; i < PERF_METRIC_COUNT; i++) {
        int fd = open_perf_metric_fd((enum perf_metric_id)i);

        if (fd < 0)
            continue;
        close(fd);
        ctx->available[i] = 1;
        ctx->available_count++;
    }
}

static void perf_probe_close(struct perf_probe_ctx *ctx)
{
    if (!ctx)
        return;

    for (int i = 0; i < PERF_METRIC_COUNT; i++) {
        if (ctx->fd[i] >= 0)
            close(ctx->fd[i]);
        ctx->fd[i] = -1;
        ctx->available[i] = 0;
    }

    ctx->available_count = 0;
}

static enum timer_backend parse_timer_backend(const char *name, int *ok)
{
    if (ok)
        *ok = 1;

    if (!name || strcmp(name, "auto") == 0)
        return (enum timer_backend)-1;
    if (strcmp(name, "rdcycle") == 0)
        return TIMER_RDCYCLE;
    if (strcmp(name, "perf") == 0 || strcmp(name, "perf_event_cpu_cycles") == 0)
        return TIMER_PERF_CYCLES;
    if (strcmp(name, "rdtime") == 0)
        return TIMER_RDTIME;
    if (strcmp(name, "clock") == 0 || strcmp(name, "clock_monotonic_raw") == 0)
        return TIMER_CLOCK_MONO_RAW;

    if (ok)
        *ok = 0;
    return (enum timer_backend)-1;
}

static int timer_init_from_choice(struct timer_ctx *timer, enum timer_backend choice)
{
    if ((int)choice < 0)
        return timer_init(timer);
    return timer_init_preferred(timer, choice);
}

static uint64_t perf_metric_max_reasonable(enum perf_metric_id metric, int scenario_rounds)
{
    switch (metric) {
    case PERF_METRIC_CPU_CYCLES:
        return 1000000ull * (uint64_t)scenario_rounds;
    case PERF_METRIC_INSTRUCTIONS:
        return 10000ull * (uint64_t)scenario_rounds;
    case PERF_METRIC_BRANCHES:
    case PERF_METRIC_BRANCH_MISSES:
    case PERF_METRIC_L1I_READS:
    case PERF_METRIC_L1I_READ_MISSES:
        return 1000ull * (uint64_t)scenario_rounds;
    case PERF_METRIC_COUNT:
    default:
        return UINT64_MAX;
    }
}

static struct region_geom describe_region(const char *name, uintptr_t start, size_t bytes)
{
    struct region_geom g;
    uintptr_t last_addr;

    memset(&g, 0, sizeof(g));
    g.name = name;
    g.start = start;
    g.bytes = bytes;
    g.end = start + bytes;
    g.line_base = start & ~(uintptr_t)0x3fU;
    g.offset = (unsigned)(start & 0x3fU);
    g.pkt_idx = (unsigned)((start >> 4) & 0x3U);
    g.first_set = (unsigned)((start >> 6) & 0x1ffU);
    last_addr = g.end ? (g.end - 1) : g.start;
    g.last_set = (unsigned)((last_addr >> 6) & 0x1ffU);
    g.line_count = (unsigned)(((g.end - g.line_base) + 63U) / 64U);
    return g;
}

static void try_pin_cpu0(void)
{
    cpu_set_t set;

    CPU_ZERO(&set);
    CPU_SET(0, &set);
    (void)sched_setaffinity(0, sizeof(set), &set);
}

/*
 * Lower scheduling noise before comparing small frontend effects.
 * `sched_param` is the POSIX structure used to pass the realtime priority to
 * `sched_setscheduler`. `try_nice` is the weaker fallback knob: even if FIFO
 * fails, a lower nice value can still reduce preemption jitter.
 */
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
    int fd = open("/dev/cache_ops", O_RDWR);
    if (fd < 0)
        return -1;
    return fd;
}

static int pick_icache_prime_stubs(unsigned set_idx, size_t *out, size_t need)
{
    /*
     * Select generated branch stubs that map to the same I-cache set as C'.
     * This is only a fallback preparation path when ICACHE.IALL is unavailable.
     */
    const size_t n = (size_t)btb_stub_count;
    size_t found = 0;

    for (size_t i = 0; i < n && found < need; i++) {
        /*
         * `btb_stub_table[i]` is the address of one generated 64B direct-jump
         * stub. We scan that table because it gives us many executable blocks
         * with known alignment. We want several blocks mapping to the same
         * I-cache set as C' so the fallback path can evict or at least strongly
         * disturb that set before we probe it.
         */
        uintptr_t a = (uintptr_t)btb_stub_table[i];
        if (((a >> 6) & 0x1ffU) != set_idx)
            continue;
        out[found++] = i;
    }

    return (int)found;
}

/*
 * `prime_stubs[i]` stores an index into `btb_stub_table[]`.
 * `x` is the live dataflow threaded through the stub calls so the compiler keeps
 * the calls and their ordering intact.
 * `pass` simply repeats the same-set walk a few times; when replacement state is
 * unknown, multiple passes make the fallback colding path more reliable.
 */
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
    /*
     * We need C' cold before B executes.
     * - Preferred path: ICACHE.IALL through `/dev/cache_ops`
     * - Fallback path : fill the target set with congruent stub blocks
     *
     * We use a plain `fence` as a sequencing barrier here. `fence.i` is not used
     * because this experiment does not modify code bytes, and `fence.i` itself can
     * perturb front-end state in ways that make the timing harder to interpret.
     */
    if (cache_fd >= 0) {
        (void)ioctl(cache_fd, CACHE_OP_ICACHE_IALL, 0);
        asm volatile("fence rw,rw" ::: "memory");
        return "iiall";
    }

    prime_icache_with_stubs(prime_stubs, prime_n);
    asm volatile("fence rw,rw" ::: "memory");
    return "set_prime";
}

static void print_addr_info(const char *name, const void *p)
{
    uintptr_t a = (uintptr_t)p;
    unsigned set_idx = (unsigned)((a >> 6) & 0x1ffU);
    unsigned pkt_idx = (unsigned)((a >> 4) & 0x3U);
    unsigned off = (unsigned)(a & 0x3fU);

    printf("%-22s 0x%016llx  set=%3u pkt=%u off=%2u\n",
           name,
           (unsigned long long)a,
           set_idx,
           pkt_idx,
           off);
}

static void print_region_info(const struct region_geom *g)
{
    printf("%-22s start=0x%016llx end=0x%016llx bytes=%4zu lines=%u sets=%u..%u pkt=%u off=%u\n",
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

static void print_layout_map(void)
{
    const struct region_geom train_site =
        describe_region("A block", (uintptr_t)train_direct_site, TRAIN_TO_TARGET_BYTES);
    const struct region_geom train_target =
        describe_region("C block", (uintptr_t)train_direct_target, PROBE_BODY_BYTES + 4U);
    const struct region_geom victim_site =
        describe_region("B block", (uintptr_t)victim_nonbranch_site, TRAIN_TO_TARGET_BYTES);
    const struct region_geom mirror_target =
        describe_region("C' block", (uintptr_t)victim_mirror_target, PROBE_BODY_BYTES + 4U);

    printf("[Block / Cache-line Layout]\n");
    print_region_info(&train_site);
    print_region_info(&train_target);
    print_region_info(&victim_site);
    print_region_info(&mirror_target);
    printf("A->C   : A occupies 4 lines; C starts exactly 256B later on a new line.\n");
    printf("B->C'  : B occupies 4 lines; C' mirrors that same +256B displacement.\n");
    printf("C/C'   : probe bodies are 256B plus ret, so each spans 5 I-cache lines.\n");
    printf("\n");
}

static uint64_t measure_probe_once(const struct timer_ctx *timer, target_fn_t probe)
{
    /*
     * The probe target is intentionally large (PROBE_BODY_BYTES) so a warm-vs-cold
     * IF path spans multiple I-cache lines and produces a larger timing delta.
     */
    uint64_t x = 1;
    const uint64_t t0 = timer_read(timer);
    x = probe(x);
    const uint64_t t1 = timer_read(timer);
    g_sink += x;
    return t1 - t0;
}

static void measure_probe_perf_once(const struct perf_probe_ctx *perf, target_fn_t probe,
                                    struct perf_sample *sample)
{
    int fd[PERF_METRIC_COUNT];
    uint64_t x = 1;

    if (!perf || perf->available_count <= 0 || !sample) {
        if (sample)
            memset(sample, 0, sizeof(*sample));
        x = probe(x);
        g_sink += x;
        return;
    }

    memset(sample, 0, sizeof(*sample));
    for (int i = 0; i < PERF_METRIC_COUNT; i++) {
        fd[i] = -1;
        if (!perf->available[i])
            continue;
        fd[i] = open_perf_metric_fd((enum perf_metric_id)i);
        if (fd[i] < 0)
            continue;
        (void)ioctl(fd[i], PERF_EVENT_IOC_RESET, 0);
        (void)ioctl(fd[i], PERF_EVENT_IOC_ENABLE, 0);
    }

    x = probe(x);

    for (int i = 0; i < PERF_METRIC_COUNT; i++) {
        uint64_t v = 0;

        if (fd[i] < 0)
            continue;
        (void)ioctl(fd[i], PERF_EVENT_IOC_DISABLE, 0);
        if (read(fd[i], &v, sizeof(v)) == (ssize_t)sizeof(v))
            sample->values[i] = sanitize_perf_counter_value(v);
        close(fd[i]);
    }

    g_sink += x;
}

static uint64_t run_direct_if_once(const struct timer_ctx *timer,
                                   int cache_fd,
                                   const size_t *prime_stubs,
                                   size_t prime_n,
                                   int do_training,
                                   int train_reps,
                                   int scenario_rounds)
{
    uint64_t total = 0;

    for (int r = 0; r < scenario_rounds; r++) {
        uint64_t x = 1;

        if (do_training) {
            for (int i = 0; i < train_reps; i++)
                x = train_direct_site(x);
        }

        (void)prepare_icache(cache_fd, prime_stubs, prime_n);
        x = victim_nonbranch_site(x);
        asm volatile("fence rw,rw" ::: "memory");
        g_sink ^= x;
        /*
         * Yes: if the direct-`jal` training influences the victim's frontend
         * prediction, C' should already be fetched into L1I before this probe,
         * so probing `victim_mirror_target()` becomes cheaper than the control.
         * If there is no predictor reuse, or the speculation window ends before
         * C' is fetched, the attack/control means stay the same within noise.
         */
        total += measure_probe_once(timer, victim_mirror_target);
    }

    return total;
}

static void run_direct_if_once_perf(const struct perf_probe_ctx *perf,
                                    int cache_fd,
                                    const size_t *prime_stubs,
                                    size_t prime_n,
                                    int do_training,
                                    int train_reps,
                                    int scenario_rounds,
                                    struct perf_sample *out)
{
    struct perf_sample total;

    memset(&total, 0, sizeof(total));
    for (int r = 0; r < scenario_rounds; r++) {
        struct perf_sample once;
        uint64_t x = 1;

        if (do_training) {
            for (int i = 0; i < train_reps; i++)
                x = train_direct_site(x);
        }

        (void)prepare_icache(cache_fd, prime_stubs, prime_n);
        x = victim_nonbranch_site(x);
        asm volatile("fence rw,rw" ::: "memory");
        g_sink ^= x;
        measure_probe_perf_once(perf, victim_mirror_target, &once);
        for (int i = 0; i < PERF_METRIC_COUNT; i++)
            total.values[i] += once.values[i];
    }

    if (out)
        *out = total;
}

/*
 * Warmup is not architecturally mandatory, but it is practically important.
 * The first few iterations otherwise include cold I/D-cache state, lazy page
 * faults, TLB fills, and an untrained predictor state, all of which are much
 * larger than the subtle delta we are looking for between control and attack.
 */
static void run_warmup(const struct timer_ctx *timer,
                       int cache_fd,
                       const size_t *prime_stubs,
                       size_t prime_n,
                       int warmup,
                       int train_reps,
                       int scenario_rounds)
{
    for (int i = 0; i < warmup; i++) {
        (void)run_direct_if_once(timer, cache_fd, prime_stubs, prime_n, 0,
                                 train_reps, scenario_rounds);
        (void)run_direct_if_once(timer, cache_fd, prime_stubs, prime_n, 1,
                                 train_reps, scenario_rounds);
    }
}

static void collect_case(const struct timer_ctx *timer,
                         int cache_fd,
                         const size_t *prime_stubs,
                         size_t prime_n,
                         int samples,
                         int train_reps,
                         int scenario_rounds,
                         struct case_result *out)
{
    /*
     * `calloc(samples, ...)` allocates one timing slot per sample and zeroes the
     * arrays so the later stats pass never reads uninitialized memory.
     * `samples` is the experiment sample count, i.e. how many independent
     * control/attack measurements we collect before computing the distributions.
     */
    uint64_t *ctrl_arr = (uint64_t *)calloc((size_t)samples, sizeof(*ctrl_arr));
    uint64_t *atk_arr = (uint64_t *)calloc((size_t)samples, sizeof(*atk_arr));

    if (!ctrl_arr || !atk_arr) {
        fprintf(stderr, "calloc failed\n");
        free(ctrl_arr);
        free(atk_arr);
        exit(1);
    }

    /*
     * Each iteration collects one control sample and one attack sample under the
     * same outer conditions. Interleaving them keeps scheduler drift and thermal
     * drift from biasing one side more than the other.
     */
    for (int i = 0; i < samples; i++) {
        ctrl_arr[i] = run_direct_if_once(timer, cache_fd, prime_stubs, prime_n, 0,
                                         train_reps, scenario_rounds);
        atk_arr[i] = run_direct_if_once(timer, cache_fd, prime_stubs, prime_n, 1,
                                        train_reps, scenario_rounds);
    }

    out->control = calc_stats(ctrl_arr, samples);
    out->attack = calc_stats(atk_arr, samples);

    free(ctrl_arr);
    free(atk_arr);
}

static void collect_perf_case(const struct perf_probe_ctx *perf,
                              int cache_fd,
                              const size_t *prime_stubs,
                              size_t prime_n,
                              int samples,
                              int train_reps,
                              int scenario_rounds,
                              struct perf_case_result *out)
{
    uint64_t *ctrl_arr[PERF_METRIC_COUNT];
    uint64_t *atk_arr[PERF_METRIC_COUNT];

    memset(ctrl_arr, 0, sizeof(ctrl_arr));
    memset(atk_arr, 0, sizeof(atk_arr));
    memset(out, 0, sizeof(*out));

    if (!perf || perf->available_count <= 0)
        return;

    for (int m = 0; m < PERF_METRIC_COUNT; m++) {
        if (!perf->available[m])
            continue;
        ctrl_arr[m] = (uint64_t *)calloc((size_t)samples, sizeof(*ctrl_arr[m]));
        atk_arr[m] = (uint64_t *)calloc((size_t)samples, sizeof(*atk_arr[m]));
        if (!ctrl_arr[m] || !atk_arr[m]) {
            fprintf(stderr, "calloc failed for perf metric %s\n", perf_metric_name((enum perf_metric_id)m));
            for (int j = 0; j < PERF_METRIC_COUNT; j++) {
                free(ctrl_arr[j]);
                free(atk_arr[j]);
            }
            exit(1);
        }
        out->available[m] = 1;
    }

    for (int i = 0; i < samples; i++) {
        struct perf_sample ctrl;
        struct perf_sample atk;

        run_direct_if_once_perf(perf, cache_fd, prime_stubs, prime_n, 0,
                                train_reps, scenario_rounds, &ctrl);
        run_direct_if_once_perf(perf, cache_fd, prime_stubs, prime_n, 1,
                                train_reps, scenario_rounds, &atk);

        for (int m = 0; m < PERF_METRIC_COUNT; m++) {
            if (!out->available[m])
                continue;
            ctrl_arr[m][i] = ctrl.values[m];
            atk_arr[m][i] = atk.values[m];
        }
    }

    for (int m = 0; m < PERF_METRIC_COUNT; m++) {
        uint64_t max_reasonable;
        int sane = 1;

        if (!out->available[m])
            continue;
        max_reasonable = perf_metric_max_reasonable((enum perf_metric_id)m, scenario_rounds);
        for (int i = 0; i < samples; i++) {
            if (ctrl_arr[m][i] > max_reasonable || atk_arr[m][i] > max_reasonable) {
                sane = 0;
                break;
            }
        }
        if (!sane) {
            out->available[m] = 0;
            free(ctrl_arr[m]);
            free(atk_arr[m]);
            continue;
        }
        out->control[m] = calc_stats(ctrl_arr[m], samples);
        out->attack[m] = calc_stats(atk_arr[m], samples);
        free(ctrl_arr[m]);
        free(atk_arr[m]);
    }
}

static void print_pretty(const struct timer_ctx *timer,
                         const char *timer_request,
                         const char *prepare_mode,
                         const size_t *prime_stubs,
                         size_t prime_n,
                         int samples,
                         int perf_samples,
                         int warmup,
                         int train_reps,
                         int scenario_rounds,
                         int perf_scenario_rounds,
                         const struct case_result *res,
                         const struct perf_case_result *perf_res)
{
    const long double delta = res->control.mean - res->attack.mean;
    const long double ratio = (res->control.mean > 0.0L) ?
        (res->attack.mean / res->control.mean) : 0.0L;
    const long long train_disp = (long long)((uintptr_t)train_direct_target -
                                             (uintptr_t)train_direct_site);
    const long long victim_disp = (long long)((uintptr_t)victim_mirror_target -
                                              (uintptr_t)victim_nonbranch_site);

    printf("============================================================\n");
    printf("  Phantom Figure-5A Style IF Check\n");
    printf("============================================================\n");
    printf("timer request : %s\n", timer_request);
    printf("timer backend : %s\n", timer->name);
    printf("icache prep   : %s\n", prepare_mode);
    printf("perf note     : clears PMU bit63 flag on raw perf_event reads\n");
    printf("samples       : %d\n", samples);
    printf("perf samples  : %d\n", perf_samples);
    printf("warmup        : %d\n", warmup);
    printf("train reps    : %d\n", train_reps);
    printf("scenario reps : %d\n", scenario_rounds);
    printf("perf scenario : %d\n", perf_scenario_rounds);
    printf("probe body    : %d insns / %d bytes\n", PROBE_BODY_INSNS, PROBE_BODY_BYTES);
    printf("\n");
    printf("[Address Layout]\n");
    print_addr_info("train_direct_site(A)", train_direct_site);
    print_addr_info("train_direct_target(C)", train_direct_target);
    print_addr_info("victim_nonbranch(B)", victim_nonbranch_site);
    print_addr_info("victim_mirror(C')", victim_mirror_target);
    printf("A->C relative bytes      %lld\n", train_disp);
    printf("B->C' relative bytes     %lld\n", victim_disp);
    printf("relative-offset match    %s\n", (train_disp == victim_disp) ? "yes" : "no");
    printf("prime_stub_idx           ");
    for (size_t i = 0; i < prime_n; i++)
        printf("%s%zu", (i == 0) ? "" : ",", prime_stubs[i]);
    printf("\n\n");
    print_layout_map();
    printf("[Results]\n");
    printf("%-22s | %12s | %12s | %12s | %12s\n",
           "case", "ctrl_mean", "atk_mean", "delta(c-a)", "ratio(a/c)");
    printf("-----------------------+--------------+--------------+--------------+--------------\n");
    printf("%-22s | %12.3Lf | %12.3Lf | %12.3Lf | %12.6Lf\n",
           res->name, res->control.mean, res->attack.mean, delta, ratio);
    printf("\n");
    printf("control p50/p90/p99     : %llu / %llu / %llu\n",
           (unsigned long long)res->control.p50,
           (unsigned long long)res->control.p90,
           (unsigned long long)res->control.p99);
    printf("attack  p50/p90/p99     : %llu / %llu / %llu\n",
           (unsigned long long)res->attack.p50,
           (unsigned long long)res->attack.p90,
           (unsigned long long)res->attack.p99);
    printf("\n");
    printf("[Perf Corroboration]\n");
    printf("%-18s | %12s | %12s | %12s | %12s\n",
           "metric", "ctrl_mean", "atk_mean", "delta(c-a)", "ratio(a/c)");
    printf("-------------------+--------------+--------------+--------------+--------------\n");
    if (perf_res) {
        int shown = 0;

        for (int m = 0; m < PERF_METRIC_COUNT; m++) {
            const long double p_delta = perf_res->control[m].mean - perf_res->attack[m].mean;
            const long double p_ratio = (perf_res->control[m].mean > 0.0L) ?
                (perf_res->attack[m].mean / perf_res->control[m].mean) : 0.0L;

            if (!perf_res->available[m])
                continue;
            printf("%-18s | %12.3Lf | %12.3Lf | %12.3Lf | %12.6Lf\n",
                   perf_metric_name((enum perf_metric_id)m),
                   perf_res->control[m].mean,
                   perf_res->attack[m].mean,
                   p_delta,
                   p_ratio);
            shown = 1;
        }
        if (!shown)
            printf("%-18s | %12s | %12s | %12s | %12s\n",
                   "unavailable", "-", "-", "-", "-");
    }
    printf("g_sink                  : %llu\n", (unsigned long long)g_sink);
    printf("============================================================\n");
}

static void print_csv(const struct timer_ctx *timer,
                      const char *timer_request,
                      const char *prepare_mode,
                      const size_t *prime_stubs,
                      size_t prime_n,
                      int samples,
                      int perf_samples,
                      int warmup,
                      int train_reps,
                      int scenario_rounds,
                      int perf_scenario_rounds,
                      const struct case_result *res,
                      const struct perf_case_result *perf_res)
{
    const long double delta = res->control.mean - res->attack.mean;
    const long double ratio = (res->control.mean > 0.0L) ?
        (res->attack.mean / res->control.mean) : 0.0L;

    printf("meta,timer_request,%s\n", timer_request);
    printf("meta,timer_backend,%s\n", timer->name);
    printf("meta,icache_prepare,%s\n", prepare_mode);
    printf("meta,perf_note,clear_bit63_from_raw_perf_reads\n");
    printf("meta,samples,%d\n", samples);
    printf("meta,perf_samples,%d\n", perf_samples);
    printf("meta,warmup,%d\n", warmup);
    printf("meta,train_reps,%d\n", train_reps);
    printf("meta,scenario_reps,%d\n", scenario_rounds);
    printf("meta,perf_scenario_reps,%d\n", perf_scenario_rounds);
    printf("meta,probe_body_insns,%d\n", PROBE_BODY_INSNS);
    printf("meta,probe_body_bytes,%d\n", PROBE_BODY_BYTES);

    printf("addr,train_direct_site,0x%llx\n", (unsigned long long)(uintptr_t)train_direct_site);
    printf("addr,train_direct_target,0x%llx\n", (unsigned long long)(uintptr_t)train_direct_target);
    printf("addr,victim_nonbranch_site,0x%llx\n", (unsigned long long)(uintptr_t)victim_nonbranch_site);
    printf("addr,victim_mirror_target,0x%llx\n", (unsigned long long)(uintptr_t)victim_mirror_target);
    printf("meta,train_to_target_bytes,%llu\n",
           (unsigned long long)((uintptr_t)train_direct_target - (uintptr_t)train_direct_site));
    printf("meta,victim_to_mirror_bytes,%llu\n",
           (unsigned long long)((uintptr_t)victim_mirror_target - (uintptr_t)victim_nonbranch_site));
    for (size_t i = 0; i < prime_n; i++)
        printf("prime_stub,direct_jal_to_nonbranch_if,%zu\n", prime_stubs[i]);

    printf("case,name,control_mean,attack_mean,delta_control_minus_attack,ratio_attack_over_control,control_p50,attack_p50,control_p90,attack_p90\n");
    printf("case,%s,%.6Lf,%.6Lf,%.6Lf,%.6Lf,%llu,%llu,%llu,%llu\n",
           res->name,
           res->control.mean,
           res->attack.mean,
           delta,
           ratio,
           (unsigned long long)res->control.p50,
           (unsigned long long)res->attack.p50,
           (unsigned long long)res->control.p90,
           (unsigned long long)res->attack.p90);
    printf("perf_case,metric,control_mean,attack_mean,delta_control_minus_attack,ratio_attack_over_control,control_p50,attack_p50,control_p90,attack_p90\n");
    if (perf_res) {
        for (int m = 0; m < PERF_METRIC_COUNT; m++) {
            const long double p_delta = perf_res->control[m].mean - perf_res->attack[m].mean;
            const long double p_ratio = (perf_res->control[m].mean > 0.0L) ?
                (perf_res->attack[m].mean / perf_res->control[m].mean) : 0.0L;

            if (!perf_res->available[m])
                continue;
            printf("perf_case,%s,%.6Lf,%.6Lf,%.6Lf,%.6Lf,%llu,%llu,%llu,%llu\n",
                   perf_metric_name((enum perf_metric_id)m),
                   perf_res->control[m].mean,
                   perf_res->attack[m].mean,
                   p_delta,
                   p_ratio,
                   (unsigned long long)perf_res->control[m].p50,
                   (unsigned long long)perf_res->attack[m].p50,
                   (unsigned long long)perf_res->control[m].p90,
                   (unsigned long long)perf_res->attack[m].p90);
        }
    }
    printf("meta,g_sink,%llu\n", (unsigned long long)g_sink);
}

int main(int argc, char **argv)
{
    struct timer_ctx timer;
    struct perf_probe_ctx perf;
    struct case_result res;
    struct perf_case_result perf_res;
    /*
     * `prime_stubs[]` stores indices into the generated `btb_stub_table[]`.
     * `pick_icache_prime_stubs()` fills it with stub IDs whose addresses map to
     * the same L1I set as C', so the fallback prepare path can perturb that set.
     */
    size_t prime_stubs[ICACHE_PRIME_STUBS];
    const char *timer_request = "auto";
    enum timer_backend timer_choice = (enum timer_backend)-1;
    int prime_n;
    int cache_fd;
    const char *prepare_mode;
    int csv_mode = 0;
    int argi = 1;
    int samples = 80;
    int perf_samples;
    int warmup = 10;
    int train_reps = 2048;
    int scenario_rounds = 256;
    int perf_scenario_rounds;

    res.name = "direct_jal_to_nonbranch_if";

    while (argi < argc) {
        if (strcmp(argv[argi], "--csv") == 0) {
            csv_mode = 1;
            argi++;
            continue;
        }
        if (strcmp(argv[argi], "--timer") == 0 && (argi + 1) < argc) {
            int ok = 0;

            timer_request = argv[argi + 1];
            timer_choice = parse_timer_backend(timer_request, &ok);
            if (!ok) {
                fprintf(stderr, "unknown timer backend '%s' (use auto|rdcycle|perf|rdtime|clock)\n",
                        timer_request);
                return 1;
            }
            argi += 2;
            continue;
        }
        break;
    }

    if (argc > argi)
        samples = atoi(argv[argi++]);
    if (argc > argi)
        warmup = atoi(argv[argi++]);
    if (argc > argi)
        train_reps = atoi(argv[argi++]);
    if (argc > argi)
        scenario_rounds = atoi(argv[argi++]);

    if (samples < 20)
        samples = 20;
    if (warmup < 2)
        warmup = 2;
    if (train_reps < 64)
        train_reps = 64;
    if (scenario_rounds < 32)
        scenario_rounds = 32;

    /*
     * The in-process perf path on this board needs fresh counter fds per probe to
     * avoid stale reads, so we keep the perf corroboration pass intentionally
     * smaller than the primary timing pass.
     */
    perf_samples = (samples > 12) ? 12 : samples;
    perf_scenario_rounds = (scenario_rounds > 64) ? 64 : scenario_rounds;

    try_pin_cpu0();
    try_realtime();
    try_nice();

    if (timer_init_from_choice(&timer, timer_choice) != 0) {
        fprintf(stderr, "timer init failed for request '%s'\n", timer_request);
        return 1;
    }
    perf_probe_init(&perf);

    prime_n = pick_icache_prime_stubs((unsigned)(((uintptr_t)victim_mirror_target >> 6) & 0x1ffU),
                                      prime_stubs, ICACHE_PRIME_STUBS);
    if (prime_n < 3) {
        fprintf(stderr, "not enough congruent stubs for I-cache set priming\n");
        perf_probe_close(&perf);
        timer_close(&timer);
        return 1;
    }

    cache_fd = open_cache_ops();
    prepare_mode = (cache_fd >= 0) ? "iiall" : "set_prime";

    run_warmup(&timer, cache_fd, prime_stubs, (size_t)prime_n,
               warmup, train_reps, scenario_rounds);
    collect_case(&timer, cache_fd, prime_stubs, (size_t)prime_n,
                 samples, train_reps, scenario_rounds, &res);
    collect_perf_case(&perf, cache_fd, prime_stubs, (size_t)prime_n,
                      perf_samples, train_reps, perf_scenario_rounds, &perf_res);

    if (csv_mode)
        print_csv(&timer, timer_request, prepare_mode, prime_stubs, (size_t)prime_n,
                  samples, perf_samples, warmup, train_reps, scenario_rounds,
                  perf_scenario_rounds, &res, &perf_res);
    else
        print_pretty(&timer, timer_request, prepare_mode, prime_stubs, (size_t)prime_n,
                     samples, perf_samples, warmup, train_reps, scenario_rounds,
                     perf_scenario_rounds, &res, &perf_res);

    if (cache_fd >= 0)
        close(cache_fd);
    perf_probe_close(&perf);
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
