// SPDX-License-Identifier: GPL-3.0-only
/*
 * C910 L1 D-Cache Test Suite
 *
 * Correct implementation based on C910 cache architecture:
 *   L1 D-Cache: 64KB, 2-way set-associative, 64B line, PIPT, FIFO replacement
 *   Address:    [Tag 63:15] [Index 14:6] [Offset 5:0]
 *               (49 bits)   (9 bits)     (6 bits)
 *   512 sets, 1024 total lines
 *
 * PIPT implications:
 *   - Cache index uses PA[14:6], not VA[14:6]
 *   - With 4KB pages: VA[11:0] = PA[11:0], so only 6 of 9 index bits are
 *     controllable from userspace (bits[11:6], covering 64 sets per page)
 *   - With 2MB hugepages: VA[20:0] = PA[20:0], all 9 index bits are
 *     controllable (bits[14:6], covering all 512 sets)
 *
 * Requires: cache_ops kernel module loaded for proper cache flush
 *   sudo insmod cache_ops/cache_ops.ko
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/perf_event.h>
#include <asm/unistd.h>
#include "cache_ops/cache_ops.h"

#define CACHE_LINE    64
#define NUM_SETS      512
#define NUM_WAYS      2
#define L1_SIZE       (NUM_SETS * NUM_WAYS * CACHE_LINE)  /* 64KB */
#define ONE_WAY_SIZE  (NUM_SETS * CACHE_LINE)             /* 32KB */

#define HUGEPAGE_SIZE (2 * 1024 * 1024)  /* 2MB */

static int cache_fd = -1;

/* ------------------------------------------------------------------ */
/*  Helpers                                                            */
/* ------------------------------------------------------------------ */

static long perf_event_open(struct perf_event_attr *attr, pid_t pid,
                            int cpu, int group, unsigned long flags)
{
    return syscall(__NR_perf_event_open, attr, pid, cpu, group, flags);
}

/*
 * Open L1 D-cache load miss counter.
 * PERF_COUNT_HW_CACHE_MISSES maps to LLC (L2) misses on C910, NOT L1.
 * Use PERF_TYPE_HW_CACHE with L1D | READ | MISS for actual L1 misses.
 */
static int perf_open_l1d_miss_counter(void)
{
    struct perf_event_attr pe;
    memset(&pe, 0, sizeof(pe));
    pe.type           = PERF_TYPE_HW_CACHE;
    pe.size           = sizeof(pe);
    pe.config         = PERF_COUNT_HW_CACHE_L1D
                      | (PERF_COUNT_HW_CACHE_OP_READ << 8)
                      | (PERF_COUNT_HW_CACHE_RESULT_MISS << 16);
    pe.disabled       = 1;
    pe.exclude_kernel = 1;
    pe.exclude_hv     = 1;
    int fd = perf_event_open(&pe, 0, -1, -1, 0);
    if (fd < 0)
        fprintf(stderr, "perf_event_open L1D miss failed: %s\n", strerror(errno));
    return fd;
}

static int perf_open_l1d_load_counter(void)
{
    struct perf_event_attr pe;
    memset(&pe, 0, sizeof(pe));
    pe.type           = PERF_TYPE_HW_CACHE;
    pe.size           = sizeof(pe);
    pe.config         = PERF_COUNT_HW_CACHE_L1D
                      | (PERF_COUNT_HW_CACHE_OP_READ << 8)
                      | (PERF_COUNT_HW_CACHE_RESULT_ACCESS << 16);
    pe.disabled       = 1;
    pe.exclude_kernel = 1;
    pe.exclude_hv     = 1;
    int fd = perf_event_open(&pe, 0, -1, -1, 0);
    if (fd < 0)
        fprintf(stderr, "perf_event_open L1D load failed: %s\n", strerror(errno));
    return fd;
}

static long long perf_measure(int perf_fd)
{
    long long count = -1;
    ioctl(perf_fd, PERF_EVENT_IOC_DISABLE, 0);
    if (read(perf_fd, &count, sizeof(count)) != sizeof(count))
        count = -1;
    return count;
}

static void perf_start(int perf_fd)
{
    ioctl(perf_fd, PERF_EVENT_IOC_RESET, 0);
    ioctl(perf_fd, PERF_EVENT_IOC_ENABLE, 0);
}

static void flush_dcache(void)
{
    if (cache_fd >= 0)
        ioctl(cache_fd, CACHE_OP_DCACHE_CIALL, 0);
}

/*
 * Try to allocate a 2MB hugepage. Falls back to regular mmap.
 * With hugepages VA[14:6] = PA[14:6], giving full control over cache sets.
 */
static char *alloc_buffer(size_t size, int *is_huge)
{
    char *buf = mmap(NULL, size, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB, -1, 0);
    if (buf != MAP_FAILED) {
        *is_huge = 1;
        return buf;
    }
    buf = mmap(NULL, size, PROT_READ | PROT_WRITE,
               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (buf == MAP_FAILED)
        return NULL;
    *is_huge = 0;
    return buf;
}

static void free_buffer(char *buf, size_t size)
{
    munmap(buf, size);
}

static int get_cache_set_from_va(uintptr_t va)
{
    return (va >> 6) & 0x1FF;
}

/* ------------------------------------------------------------------ */
/*  Test 1: Cold Cache — all accesses should miss                      */
/* ------------------------------------------------------------------ */

static void test_cold_cache(void)
{
    printf("\n");
    printf("============================================================\n");
    printf("  Test 1: Cold Cache (flush then read)\n");
    printf("============================================================\n");

    int is_huge = 0;
    char *buf = alloc_buffer(HUGEPAGE_SIZE, &is_huge);
    if (!buf) { perror("alloc"); return; }

    printf("  Buffer: %s\n", is_huge ? "2MB hugepage (PA=VA for index bits)"
                                     : "regular pages (PA[14:12] uncontrolled)");
    memset(buf, 0xAA, L1_SIZE);

    flush_dcache();

    int pfd = perf_open_l1d_miss_counter();
    int lfd = perf_open_l1d_load_counter();
    if (pfd < 0) goto out;

    perf_start(pfd);
    if (lfd >= 0) perf_start(lfd);

    volatile int sum = 0;
    for (int s = 0; s < NUM_SETS; s++)
        sum += buf[s * CACHE_LINE];

    long long misses = perf_measure(pfd);
    long long loads = (lfd >= 0) ? perf_measure(lfd) : -1;
    printf("  Accesses : %d lines (stride 64B, covering way 0)\n", NUM_SETS);
    printf("  L1D loads: %lld\n", loads);
    printf("  L1D miss : %lld\n", misses);
    printf("  Miss rate: %.1f%%\n", (misses > 0 && loads > 0) ? (double)misses / loads * 100 : 0.0);
    printf("  Expected : ~100%% (all cold)\n");
    close(pfd);
    if (lfd >= 0) close(lfd);
out:
    free_buffer(buf, HUGEPAGE_SIZE);
}

/* ------------------------------------------------------------------ */
/*  Test 2: Warm Cache — fill then re-read, should all hit             */
/* ------------------------------------------------------------------ */

static void test_warm_cache(void)
{
    printf("\n");
    printf("============================================================\n");
    printf("  Test 2: Warm Cache (fill + re-read)\n");
    printf("============================================================\n");

    int is_huge = 0;
    char *buf = alloc_buffer(HUGEPAGE_SIZE, &is_huge);
    if (!buf) { perror("alloc"); return; }

    printf("  Buffer: %s\n", is_huge ? "2MB hugepage" : "regular pages");

    flush_dcache();

    /* Fill way 0: 512 lines */
    for (int s = 0; s < NUM_SETS; s++)
        buf[s * CACHE_LINE] = (char)s;

    /* Now re-read — should all hit */
    int pfd = perf_open_l1d_miss_counter();
    int lfd = perf_open_l1d_load_counter();
    if (pfd < 0) goto out;

    perf_start(pfd);
    if (lfd >= 0) perf_start(lfd);

    volatile int sum = 0;
    for (int s = 0; s < NUM_SETS; s++)
        sum += buf[s * CACHE_LINE];

    long long misses = perf_measure(pfd);
    long long loads = (lfd >= 0) ? perf_measure(lfd) : -1;
    printf("  Pre-filled: 512 lines in way 0 (32KB)\n");
    printf("  Re-read   : %d lines\n", NUM_SETS);
    printf("  L1D loads : %lld\n", loads);
    printf("  L1D miss  : %lld\n", misses);
    printf("  Miss rate : %.1f%%\n", (misses > 0 && loads > 0) ? (double)misses / loads * 100 : 0.0);
    printf("  Expected  : ~0%% (all warm)\n");
    close(pfd);
    if (lfd >= 0) close(lfd);
out:
    free_buffer(buf, HUGEPAGE_SIZE);
}

/* ------------------------------------------------------------------ */
/*  Test 3: Fill both ways (64KB), re-read, then trigger FIFO evict   */
/* ------------------------------------------------------------------ */

static void test_fill_both_ways(void)
{
    printf("\n");
    printf("============================================================\n");
    printf("  Test 3: Fill Both Ways (64KB) + FIFO Eviction\n");
    printf("============================================================\n");

    int is_huge = 0;
    char *buf = alloc_buffer(HUGEPAGE_SIZE, &is_huge);
    if (!buf) { perror("alloc"); return; }

    printf("  Buffer: %s\n", is_huge ? "2MB hugepage" : "regular pages");

    flush_dcache();

    /*
     * Fill way 0: buf[s * 64] for s = 0..511  (offset 0..32767)
     * Fill way 1: buf[32768 + s * 64]          (offset 32768..65535)
     *
     * With hugepages, these two groups have the same PA[14:6] (same set)
     * but different PA[63:15] (different tag), so they occupy way 0 and way 1.
     */
    for (int s = 0; s < NUM_SETS; s++)
        buf[s * CACHE_LINE] = (char)s;
    for (int s = 0; s < NUM_SETS; s++)
        buf[ONE_WAY_SIZE + s * CACHE_LINE] = (char)s;

    /* Part A: re-read all 1024 lines — should all hit */
    int pfd = perf_open_l1d_miss_counter();
    int lfd = perf_open_l1d_load_counter();
    if (pfd < 0) goto out;

    perf_start(pfd);
    if (lfd >= 0) perf_start(lfd);

    volatile int sum = 0;
    for (int s = 0; s < NUM_SETS; s++)
        sum += buf[s * CACHE_LINE];
    for (int s = 0; s < NUM_SETS; s++)
        sum += buf[ONE_WAY_SIZE + s * CACHE_LINE];

    long long misses = perf_measure(pfd);
    long long loads = (lfd >= 0) ? perf_measure(lfd) : -1;
    printf("\n  Part A: Re-read 1024 lines (64KB, both ways)\n");
    printf("  L1D loads: %lld,  L1D miss: %lld\n", loads, misses);
    printf("  Miss rate: %.1f%%\n", (loads > 0) ? (double)misses / loads * 100 : 0.0);
    printf("  Expected : ~0%%\n");
    close(pfd);
    if (lfd >= 0) close(lfd);

    /*
     * Part B: access a 3rd address per set → triggers FIFO eviction.
     * buf[64KB + s*64] has same PA[14:6] as way 0 and way 1 entries,
     * but different tag. FIFO will evict the oldest entry (way 0).
     */
    pfd = perf_open_l1d_miss_counter();
    lfd = perf_open_l1d_load_counter();
    if (pfd < 0) goto out;

    perf_start(pfd);
    if (lfd >= 0) perf_start(lfd);

    for (int s = 0; s < NUM_SETS; s++)
        sum += buf[L1_SIZE + s * CACHE_LINE];

    misses = perf_measure(pfd);
    loads = (lfd >= 0) ? perf_measure(lfd) : -1;
    printf("\n  Part B: Access 3rd address per set (eviction)\n");
    printf("  L1D loads: %lld,  L1D miss: %lld\n", loads, misses);
    printf("  Miss rate: %.1f%%\n", (loads > 0) ? (double)misses / loads * 100 : 0.0);
    printf("  Expected : ~100%% (compulsory misses, FIFO evicts way 0)\n");
    close(pfd);
    if (lfd >= 0) close(lfd);

    /* Part C: re-read way 0 — should miss (was evicted) */
    pfd = perf_open_l1d_miss_counter();
    lfd = perf_open_l1d_load_counter();
    if (pfd < 0) goto out;

    perf_start(pfd);
    if (lfd >= 0) perf_start(lfd);

    for (int s = 0; s < NUM_SETS; s++)
        sum += buf[s * CACHE_LINE];

    misses = perf_measure(pfd);
    loads = (lfd >= 0) ? perf_measure(lfd) : -1;
    printf("\n  Part C: Re-read way 0 (was evicted by FIFO)\n");
    printf("  L1D loads: %lld,  L1D miss: %lld\n", loads, misses);
    printf("  Miss rate: %.1f%%\n", (loads > 0) ? (double)misses / loads * 100 : 0.0);
    printf("  Expected : ~100%% (evicted data)\n");
    close(pfd);
    if (lfd >= 0) close(lfd);

out:
    free_buffer(buf, HUGEPAGE_SIZE);
}

/* ------------------------------------------------------------------ */
/*  Test 4: Same-set conflict (2-way + 1 = eviction)                   */
/* ------------------------------------------------------------------ */

static void test_same_set_conflict(void)
{
    printf("\n");
    printf("============================================================\n");
    printf("  Test 4: Same-Set Conflict (verify 2-way associativity)\n");
    printf("============================================================\n");

    int is_huge = 0;
    char *buf = alloc_buffer(HUGEPAGE_SIZE, &is_huge);
    if (!buf) { perror("alloc"); return; }

    if (!is_huge) {
        printf("  WARNING: no hugepage, set mapping may be inaccurate\n");
    }

    flush_dcache();

    /*
     * Three addresses mapping to Set 0 (with hugepage):
     *   A = buf[0]           → PA[14:6] = 0, tag = T_A
     *   B = buf[32768]       → PA[14:6] = 0, tag = T_B  (32KB = 2^15)
     *   C = buf[65536]       → PA[14:6] = 0, tag = T_C  (64KB = 2^16)
     *
     * 2-way cache can hold A and B simultaneously.
     * Accessing C evicts A (FIFO: A was loaded first).
     */
    uintptr_t addr_a = (uintptr_t)&buf[0];
    uintptr_t addr_b = (uintptr_t)&buf[ONE_WAY_SIZE];
    uintptr_t addr_c = (uintptr_t)&buf[L1_SIZE];

    printf("  Address A: %p  (VA set = %d)\n", (void*)addr_a, get_cache_set_from_va(addr_a));
    printf("  Address B: %p  (VA set = %d)\n", (void*)addr_b, get_cache_set_from_va(addr_b));
    printf("  Address C: %p  (VA set = %d)\n", (void*)addr_c, get_cache_set_from_va(addr_c));
    printf("  Stride = 32KB between each (same set, different tag)\n\n");

    /* Load A and B into set 0 */
    buf[0] = 'A';
    buf[ONE_WAY_SIZE] = 'B';

    /* Re-read A and B — should hit */
    int pfd = perf_open_l1d_miss_counter();
    if (pfd < 0) goto out;
    perf_start(pfd);
    volatile char v = buf[0];
    v = buf[ONE_WAY_SIZE];
    long long misses = perf_measure(pfd);
    printf("  Step 1: Read A, B again  → L1D miss = %lld (expect 0)\n", misses);
    close(pfd);

    /* Load C — evicts A (FIFO) */
    buf[L1_SIZE] = 'C';

    /* Read B — should still hit (not evicted) */
    pfd = perf_open_l1d_miss_counter();
    if (pfd < 0) goto out;
    perf_start(pfd);
    v = buf[ONE_WAY_SIZE];
    misses = perf_measure(pfd);
    printf("  Step 2: Read B after C   → L1D miss = %lld (expect 0, B not evicted)\n", misses);
    close(pfd);

    /* Read A — should miss (was evicted by FIFO when C loaded) */
    pfd = perf_open_l1d_miss_counter();
    if (pfd < 0) goto out;
    perf_start(pfd);
    v = buf[0];
    misses = perf_measure(pfd);
    printf("  Step 3: Read A after C   → L1D miss = %lld (expect 1, A evicted by FIFO)\n", misses);
    close(pfd);

    (void)v;
out:
    free_buffer(buf, HUGEPAGE_SIZE);
}

/* ------------------------------------------------------------------ */
/*  Test 5: Cache hierarchy latency (L1 vs L2 vs DRAM)                */
/* ------------------------------------------------------------------ */

static void test_cache_hierarchy(void)
{
    printf("\n");
    printf("============================================================\n");
    printf("  Test 5: Cache Hierarchy — L1 / L2 / DRAM\n");
    printf("============================================================\n");

    struct {
        const char *label;
        size_t size;
    } levels[] = {
        { "  32KB  (< L1 64KB)",    32 * 1024 },
        { "  64KB  (= L1 64KB)",    64 * 1024 },
        { " 128KB  (> L1, < L2)",  128 * 1024 },
        { " 512KB  (< L2 1MB)",    512 * 1024 },
        { "   1MB  (= L2 1MB)",   1024 * 1024 },
        { "   4MB  (> L2 1MB)",   4096 * 1024 },
    };
    int n = sizeof(levels) / sizeof(levels[0]);

    printf("\n  %-25s %10s %10s %10s %10s\n", "Data Size", "Lines", "L1D loads", "L1D miss", "Miss %%");
    printf("  %-25s %10s %10s %10s %10s\n", "-------------------------",
           "----------", "----------", "----------", "----------");

    for (int i = 0; i < n; i++) {
        size_t sz = levels[i].size;
        size_t alloc = sz < HUGEPAGE_SIZE ? HUGEPAGE_SIZE : sz;
        int is_huge = 0;
        char *buf = alloc_buffer(alloc, &is_huge);
        if (!buf) continue;

        memset(buf, 0x55, sz);
        flush_dcache();

        int accesses = sz / CACHE_LINE;
        int pfd = perf_open_l1d_miss_counter();
        int lfd = perf_open_l1d_load_counter();
        if (pfd < 0) { free_buffer(buf, alloc); continue; }

        perf_start(pfd);
        if (lfd >= 0) perf_start(lfd);

        volatile int sum = 0;
        for (size_t off = 0; off < sz; off += CACHE_LINE)
            sum += buf[off];

        long long misses = perf_measure(pfd);
        long long loads = (lfd >= 0) ? perf_measure(lfd) : -1;
        double rate = loads > 0 ? (double)misses / loads * 100 : 0;
        printf("  %-25s %10d %10lld %10lld %8.1f%%\n",
               levels[i].label, accesses, loads, misses, rate);

        close(pfd);
        if (lfd >= 0) close(lfd);
        free_buffer(buf, alloc);
    }

    printf("\n  Interpretation:\n");
    printf("  - Size <= 64KB  → mostly L1 hits (low miss rate)\n");
    printf("  - Size  ~ 1MB   → L2 hits dominate\n");
    printf("  - Size  > 1MB   → DRAM accesses increase\n");
}

/* ------------------------------------------------------------------ */
/*  Test 6: Verify PIPT — 4KB page vs hugepage set coverage           */
/* ------------------------------------------------------------------ */

static void test_pipt_set_coverage(void)
{
    printf("\n");
    printf("============================================================\n");
    printf("  Test 6: PIPT Set Coverage (4KB page vs 2MB hugepage)\n");
    printf("============================================================\n");

    printf("\n  --- 4KB regular pages ---\n");
    {
        char *buf = mmap(NULL, L1_SIZE, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (buf == MAP_FAILED) { perror("mmap"); return; }

        int set_seen[NUM_SETS] = {0};
        int unique_sets = 0;
        for (int i = 0; i < L1_SIZE / CACHE_LINE; i++) {
            int set = get_cache_set_from_va((uintptr_t)&buf[i * CACHE_LINE]);
            if (!set_seen[set]) {
                set_seen[set] = 1;
                unique_sets++;
            }
        }
        printf("  VA set indices covered: %d / %d\n", unique_sets, NUM_SETS);
        printf("  Note: with 4KB pages, only VA[11:6] = PA[11:6] (6 bits = 64 sets/page)\n");
        printf("  The 64KB buffer spans 16 pages, but PA[14:12] depends on physical\n");
        printf("  allocation — actual PA set coverage may differ from VA set coverage.\n");

        munmap(buf, L1_SIZE);
    }

    printf("\n  --- 2MB hugepage ---\n");
    {
        char *buf = mmap(NULL, HUGEPAGE_SIZE, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB, -1, 0);
        if (buf == MAP_FAILED) {
            printf("  Hugepage allocation failed (configure: echo 4 > /proc/sys/vm/nr_hugepages)\n");
            printf("  Without hugepages, cache set tests may be imprecise.\n");
            return;
        }

        int set_seen[NUM_SETS] = {0};
        int unique_sets = 0;
        for (int i = 0; i < L1_SIZE / CACHE_LINE; i++) {
            int set = get_cache_set_from_va((uintptr_t)&buf[i * CACHE_LINE]);
            if (!set_seen[set]) {
                set_seen[set] = 1;
                unique_sets++;
            }
        }
        printf("  VA set indices covered: %d / %d\n", unique_sets, NUM_SETS);
        printf("  With 2MB hugepage: VA[20:0] = PA[20:0], so VA sets = PA sets.\n");
        printf("  All %d sets are accurately targeted.\n", unique_sets);

        munmap(buf, HUGEPAGE_SIZE);
    }
}

/* ------------------------------------------------------------------ */
/*  Main                                                               */
/* ------------------------------------------------------------------ */

static void print_usage(const char *prog)
{
    printf("C910 L1 D-Cache Test Suite\n");
    printf("Usage: %s [test_num]\n\n", prog);
    printf("  0  Run all tests\n");
    printf("  1  Cold cache (flush + read)\n");
    printf("  2  Warm cache (fill + re-read)\n");
    printf("  3  Fill both ways + FIFO eviction\n");
    printf("  4  Same-set conflict (2-way verify)\n");
    printf("  5  Cache hierarchy (L1/L2/DRAM)\n");
    printf("  6  PIPT set coverage (4KB vs hugepage)\n");
    printf("\nPrerequisites:\n");
    printf("  sudo insmod cache_ops/cache_ops.ko\n");
    printf("  sudo sysctl kernel.perf_event_paranoid=-1\n");
    printf("  echo 4 | sudo tee /proc/sys/vm/nr_hugepages  (recommended)\n");
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    int test = atoi(argv[1]);

    printf("C910 L1 D-Cache: 64KB, 2-way, 64B line, PIPT, FIFO\n");
    printf("Address format: [Tag 63:15] [Index 14:6] [Offset 5:0]\n");

    cache_fd = open("/dev/cache_ops", O_RDWR);
    if (cache_fd < 0) {
        printf("WARNING: /dev/cache_ops not available.\n");
        printf("  Cache flush will be skipped — results may be inaccurate.\n");
        printf("  Load module: sudo insmod cache_ops/cache_ops.ko\n");
    }

    if (test == 0 || test == 1) test_cold_cache();
    if (test == 0 || test == 2) test_warm_cache();
    if (test == 0 || test == 3) test_fill_both_ways();
    if (test == 0 || test == 4) test_same_set_conflict();
    if (test == 0 || test == 5) test_cache_hierarchy();
    if (test == 0 || test == 6) test_pipt_set_coverage();

    printf("\n============================================================\n");

    if (cache_fd >= 0)
        close(cache_fd);

    return 0;
}
