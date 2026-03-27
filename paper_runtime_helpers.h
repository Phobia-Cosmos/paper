#ifndef PAPER_RUNTIME_HELPERS_H
#define PAPER_RUNTIME_HELPERS_H

#include <sched.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>

/* 这些 helper 是跨实验目录可复用的“运行时杂项”：
 * - 尝试把线程固定到 CPU0、提升调度优先级、降低 nice；
 * - 读取简单 sysfs/procfs 数值；
 * - 选择与 footprint 互素的步长，保证访问序列遍历完整个集合；
 * - 输出统一的 key/value 文本。 */
static inline void try_pin_cpu0(void)
{
    cpu_set_t set;

    CPU_ZERO(&set);
    CPU_SET(0, &set);
    (void)sched_setaffinity(0, sizeof(set), &set);
}

static inline void try_realtime(void)
{
    struct sched_param sp;

    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 80;
    (void)sched_setscheduler(0, SCHED_FIFO, &sp);
}

static inline void try_nice(void)
{
    (void)setpriority(PRIO_PROCESS, 0, -20);
}

static inline uint64_t read_decimal_file_u64(const char *path)
{
    FILE *fp;
    unsigned long long value = 0;

    if (!path)
        return 0;

    fp = fopen(path, "r");
    if (!fp)
        return 0;

    if (fscanf(fp, "%llu", &value) != 1)
        value = 0;

    fclose(fp);
    return (uint64_t)value;
}

/* 这里不是求“最小公倍数”，而是求 gcd。目的正好相反：
 * 只有 step 与 n 互素时，idx += step (mod n) 才会在重复前遍历完整个 0..n-1。 */
static inline size_t gcd_size_t(size_t a, size_t b)
{
    while (b != 0) {
        const size_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static inline size_t choose_coprime_step(size_t n)
{
    size_t cand;

    if (n <= 1)
        return 1;

    cand = (n / 2) + 1;
    if (cand >= n)
        cand = n - 1;
    if (cand == 0)
        cand = 1;

    for (size_t i = 0; i < n; i++) {
        size_t step = cand + i;

        if (step >= n)
            step = (step % (n - 1)) + 1;
        if (gcd_size_t(step, n) == 1)
            return step;
    }

    return 1;
}

static inline uint64_t xorshift64(uint64_t *state)
{
    uint64_t x = *state;

    if (x == 0)
        x = 0x9e3779b97f4a7c15ull;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return x;
}

static inline void print_section(const char *title)
{
    printf("\n==== %s ====\n", title);
}

static inline void print_kv_str(const char *key, const char *value)
{
    printf("  %-28s\t: %s\n", key, value ? value : "");
}

static inline void print_kv_u64(const char *key, uint64_t value)
{
    printf("  %-28s\t: %llu\n", key, (unsigned long long)value);
}

static inline void print_kv_hex(const char *key, uint64_t value)
{
    printf("  %-28s\t: 0x%llx\n", key, (unsigned long long)value);
}

static inline void print_kv_double(const char *key, double value)
{
    printf("  %-28s\t: %.6f\n", key, value);
}

static inline void print_index_preview(const char *key,
                                       const size_t *idxs,
                                       size_t count,
                                       size_t limit)
{
    printf("  %-28s\t: ", key);
    if (!idxs || count == 0) {
        printf("(none)\n");
        return;
    }

    const size_t show = (count < limit) ? count : limit;
    for (size_t i = 0; i < show; i++) {
        printf("%zu", idxs[i]);
        if (i + 1 != show)
            printf(", ");
    }
    if (count > show)
        printf(" ... (%zu total)", count);
    else
        printf(" (%zu total)", count);
    printf("\n");
}

#endif
