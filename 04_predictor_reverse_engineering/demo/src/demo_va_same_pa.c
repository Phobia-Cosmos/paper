#define _GNU_SOURCE

#include "../../paper_user_kernel_page_bridge.h"
#include "../../paper_runtime_helpers.h"
#include "../../timer_backend.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

/*
 * 这个 demo 现在分成三层：
 * 1) 基础 alias 层：证明“同一个 memfd backing / 同一个 offset 可以映射成两个不同 user VA，
 *    最终落到同一个物理页帧”；
 * 2) kernel bridge 查询层：把某个 user VA 显式交给内核，要求内核 pin page 后返回 PFN / PA /
 *    direct-map alias；
 * 3) kernel touch + user probe 层：让内核经由同一物理页的 kernel alias 修改这一页，随后用户态
 *    立刻 probe 同一 cache line，看它是否因为 kernel touch 而变热。
 *
 * 这样就对应用户当前想做的完整路径：
 *   user page -> phys addr -> kernel direct map alias -> normal syscall/ioctl touch -> user probe
 */
#ifndef MFD_CLOEXEC
#define MFD_CLOEXEC 0x0001U
#endif

enum {
    k_probe_rounds = 128,
    k_evict_bytes = 32 * 1024 * 1024,
    k_cacheline_bytes = 64,
};

static const uint64_t k_known_board_direct_map_start = 0xffffffd800000000ull;
static const uint64_t k_known_board_va_pa_offset = 0xffffffd7ffe00000ull;
static const char *k_default_bridge_device = PAPER_UKPB_DEFAULT_DEVICE;
static volatile uint64_t g_probe_sink = 0;

struct pagemap_info {
    uint64_t entry;
    uint64_t pfn;
    int present;
    int swapped;
    int file_or_shared_anon;
    int soft_dirty;
};

struct demo_alias_mapping {
    int fd;
    uint64_t page_sz;
    uint8_t *va1;
    uint8_t *va2;
};

struct latency_summary {
    uint64_t min;
    uint64_t max;
    uint64_t median;
    uint64_t p90;
    double mean;
};

static int x_memfd_create(const char *name, unsigned int flags)
{
#ifdef SYS_memfd_create
    return (int)syscall(SYS_memfd_create, name, flags);
#else
    (void)name;
    (void)flags;
    errno = ENOSYS;
    return -1;
#endif
}

/* pagemap 与 smaps 的本质区别：
 * - smaps 是“按 VMA 聚合”的统计视图。一个 VMA 是一段连续虚拟地址区间 + 一组统一属性；
 *   内核按这段区间汇总 RSS/PSS/AnonHugePages/权限等统计，所以它属于“VMA 级别”而不是“每页级别”。
 * - pagemap 则是“按虚拟页编号索引”的页级状态表。每个虚拟页都有自己的 64-bit 条目，
 *   属于进程地址空间中该虚拟页的属性，而不是整个进程共享一个总属性。 */
static int read_pagemap_entry(uintptr_t va, uint64_t page_sz, uint64_t *entry)
{
    int fd;
    off_t off;
    ssize_t n;

    if (!entry || page_sz == 0)
        return -1;

    fd = open("/proc/self/pagemap", O_RDONLY);
    if (fd < 0)
        return -1;

    off = (off_t)((va / page_sz) * 8ULL);
    n = pread(fd, entry, sizeof(*entry), off);
    close(fd);
    if (n != (ssize_t)sizeof(*entry))
        return -1;
    return 0;
}

static void decode_pagemap_entry(uint64_t entry, struct pagemap_info *info)
{
    if (!info)
        return;

    info->entry = entry;
    info->present = (int)((entry >> 63) & 1U);
    info->swapped = (int)((entry >> 62) & 1U);
    info->file_or_shared_anon = (int)((entry >> 61) & 1U);
    info->soft_dirty = (int)((entry >> 55) & 1U);
    info->pfn = entry & ((1ULL << 55) - 1ULL);
}

static void print_va_decode(const char *name, uintptr_t va)
{
    unsigned line_off = (unsigned)(va & 0x3fULL);
    unsigned set_idx = (unsigned)((va >> 6) & 0x1ffULL);
    unsigned pkt_idx = (unsigned)((va >> 4) & 0x3ULL);

    printf("%s: VA=0x%lx set_idx[14:6]=%u pkt_idx[5:4]=%u line_off[5:0]=%u\n",
           name,
           (unsigned long)va,
           set_idx,
           pkt_idx,
           line_off);
}

static void print_page_size_note(uint64_t page_sz)
{
    printf("Page-size note:\n");
    printf("  sysconf(_SC_PAGESIZE) 返回的是 Linux 当前基页粒度（单位：字节）；当前看到的是 %llu bytes。\n",
           (unsigned long long)page_sz);
    printf("  在常规用户态映射里，它也是缺页时建立 PTE 的基本页大小。\n");
}

/* 同一物理页帧在同一进程里出现多个 user VA alias 的典型用途包括：
 * - 共享内存 / IPC（不同组件拿到同一 backing 的不同映射）；
 * - 文件或 memfd 在多个窗口中重复映射；
 * - JIT / sandbox 场景里用不同权限视图（如 RW alias / RX alias）；
 * - cache synonym、VA/PA 行为、用户/内核共享 backing 的研究。 */
static void print_alias_note(void)
{
    printf("Alias note:\n");
    printf("  同一个 fd + offset 可以在同一进程里产生多个 user VA alias。\n");
    printf("  这在共享内存、JIT 双视图、文件重复映射、以及 cache/VA/PA 实验里都很常见。\n");
}

/* folio 可以理解成“更现代的 page-cache / 内存页块抽象”：
 * - 老代码常以 struct page 为单位思考；
 * - folio 把“一个或多个连续 base pages 构成的同一逻辑内存块”当作统一对象来管理，
 *   便于 page cache、THP、readahead 等路径减少拆分和重复处理。 */
static void print_fault_path_note(void)
{
    printf("Fault-path note:\n");
    printf("  mmap 主要建立 VMA；对 memfd/shmem backing 的物理页通常要到首次访问时才缺页装入。\n");
    printf("  在 RevyOS Linux 源码里，这条路径大致是 mmap_region() -> shmem_fault() -> shmem_get_folio_gfp()。\n");
    printf("  其中 folio 是内核里比 struct page 更高层的页块抽象。\n");
}

/* 当前板上 direct map / physmap 已通过本地验证文档固定下来：
 * - direct map start = 0xffffffd800000000
 * - va_pa_offset     = 0xffffffd7ffe00000
 * 这确实“可以利用”，但前提依然是先知道 user page 对应的 phys addr/PFN。 */
static void print_direct_map_note(void)
{
    printf("Direct-map note:\n");
    printf("  当前板上已知 direct-map 起点约为 0x%016llx，va_pa_offset 约为 0x%016llx。\n",
           (unsigned long long)k_known_board_direct_map_start,
           (unsigned long long)k_known_board_va_pa_offset);
    printf("  这说明 physmap 基址是固定已知的；但若没有 PFN/PA，单靠基址仍无法推出某个 user page 的 kernel alias。\n");
    printf("  因而最实用的显式方案仍然是：把 user VA 交给内核，由内核 pin page 后回填 PFN/PA/kernel alias。\n");
}

/* 用户虚拟页最终当然会映射到物理页；用户页和内核页共享的是同一套物理 DRAM，
 * 只是分别被映射进不同的虚拟地址空间。
 *
 * 那些物理空间里“已经被占用”的部分，通常是：
 * - 内核映像、设备 MMIO、reserved-memory、固件区、页表、伙伴系统已占页等；
 * - 用户态分配只会从内核认定为“可分配 RAM”的 zone / buddy / page cache / shmem 池中拿页，
 *   不会自己踩到 MMIO 或保留区。
 *
 * 内核当然能访问用户页：
 * - 走页表翻译后直接 copy_{to,from}_user；
 * - 或 pin_user_pages_fast() 拿到 struct page；
 * - 再通过 direct-map alias / kmap_local_page 访问。 */
static void print_address_space_note(void)
{
    printf("Address-space note:\n");
    printf("  user VA 最终会落到物理页；这些物理页与内核使用的是同一片 DRAM，只是 VA 视角不同。\n");
    printf("  用户页来自内核页分配器认定的可用 RAM，不会直接分到 MMIO / reserved 区。\n");
    printf("  内核可以 pin/fault 用户页后，通过 direct-map alias 或 kmap 路径访问同一 backing page。\n");
}

static void print_pagemap_info(const char *name, uintptr_t va, uint64_t entry)
{
    struct pagemap_info info;

    decode_pagemap_entry(entry, &info);
    printf("  %s: VA=0x%lx entry=0x%016" PRIx64
           " present=%d swapped=%d file/shared_anon=%d soft_dirty=%d pfn=0x%llx\n",
           name,
           (unsigned long)va,
           info.entry,
           info.present,
           info.swapped,
           info.file_or_shared_anon,
           info.soft_dirty,
           (unsigned long long)info.pfn);
}

static int demo_alias_mapping_init(struct demo_alias_mapping *m)
{
    if (!m)
        return -1;

    memset(m, 0, sizeof(*m));
    m->fd = -1;

    {
        long pg = sysconf(_SC_PAGESIZE);
        if (pg <= 0)
            return -1;
        m->page_sz = (uint64_t)pg;
    }

    m->fd = x_memfd_create("same-pa-demo", MFD_CLOEXEC);
    if (m->fd < 0)
        return -1;

    if (ftruncate(m->fd, (off_t)m->page_sz) != 0)
        return -1;

    m->va1 = (uint8_t *)mmap(NULL, (size_t)m->page_sz, PROT_READ | PROT_WRITE, MAP_SHARED, m->fd, 0);
    if (m->va1 == MAP_FAILED) {
        m->va1 = NULL;
        return -1;
    }

    m->va2 = (uint8_t *)mmap(NULL, (size_t)m->page_sz, PROT_READ | PROT_WRITE, MAP_SHARED, m->fd, 0);
    if (m->va2 == MAP_FAILED) {
        m->va2 = NULL;
        return -1;
    }

    return 0;
}

static void demo_alias_mapping_destroy(struct demo_alias_mapping *m)
{
    if (!m)
        return;

    if (m->va2)
        munmap(m->va2, (size_t)m->page_sz);
    if (m->va1)
        munmap(m->va1, (size_t)m->page_sz);
    if (m->fd >= 0)
        close(m->fd);

    m->fd = -1;
    m->va1 = NULL;
    m->va2 = NULL;
    m->page_sz = 0;
}

static int run_alias_demo(struct demo_alias_mapping *m)
{
    uint64_t e1 = 0;
    uint64_t e2 = 0;

    if (!m || !m->va1 || !m->va2)
        return -1;

    print_page_size_note(m->page_sz);
    print_alias_note();
    print_direct_map_note();
    print_address_space_note();

    printf("\nTwo different VAs mapping the same file offset:\n");
    printf("  va1=%p\n", (void *)m->va1);
    printf("  va2=%p\n", (void *)m->va2);
    if (m->va1 == m->va2)
        printf("  [warn] va1==va2 (unexpected); rerun to get distinct VAs\n");

    print_va_decode("va1", (uintptr_t)m->va1);
    print_va_decode("va2", (uintptr_t)m->va2);

    m->va1[0] = 0x00;
    m->va2[0] = 0x00;
    print_fault_path_note();

    printf("\nCoherence check through shared physical backing:\n");
    m->va1[128] = 0x5a;
    printf("  write va1[128]=0x5a, read va2[128]=0x%02x\n", m->va2[128]);
    m->va2[256] = 0xa5;
    printf("  write va2[256]=0xa5, read va1[256]=0x%02x\n", m->va1[256]);

    printf("\nOptional strong check via /proc/self/pagemap:\n");
    if (read_pagemap_entry((uintptr_t)m->va1, m->page_sz, &e1) == 0 &&
        read_pagemap_entry((uintptr_t)m->va2, m->page_sz, &e2) == 0) {
        print_pagemap_info("va1", (uintptr_t)m->va1, e1);
        print_pagemap_info("va2", (uintptr_t)m->va2, e2);

        if (((e1 >> 63) & 1U) && ((e2 >> 63) & 1U)) {
            const uint64_t pfn1 = e1 & ((1ULL << 55) - 1ULL);
            const uint64_t pfn2 = e2 & ((1ULL << 55) - 1ULL);

            if (pfn1 != 0 && pfn2 != 0) {
                if (pfn1 == pfn2)
                    printf("  [proof] same PFN => same physical page frame.\n");
                else
                    printf("  [note] PFN differs; this would contradict the alias assumption and needs re-check.\n");
            } else {
                printf("  [note] present=1 but PFN field is 0: PFN is likely intentionally hidden to unprivileged readers.\n");
                printf("  [note] Coherence via va1/va2 still proves shared backing, but not with a PFN printout.\n");
            }
        }
    } else {
        printf("  [note] failed to read /proc/self/pagemap: %s\n", strerror(errno));
    }

    return 0;
}

static const char *paper_ukpb_status_name(int status)
{
    switch (status) {
    case PAPER_UKPB_STATUS_OK:
        return "ok";
    case PAPER_UKPB_STATUS_NOT_PRESENT:
        return "not_present";
    case PAPER_UKPB_STATUS_PIN_FAILED:
        return "pin_failed";
    case PAPER_UKPB_STATUS_NO_KERNEL_ALIAS:
        return "no_kernel_alias";
    case PAPER_UKPB_STATUS_BAD_RANGE:
        return "bad_range";
    default:
        return "unknown";
    }
}

static void print_bridge_req(const char *title, const struct paper_ukpb_req *req)
{
    if (!req)
        return;

    printf("%s\n", title);
    printf("  status=%d (%s) bytes_done=%llu\n",
           req->status,
           paper_ukpb_status_name(req->status),
           (unsigned long long)req->bytes_done);
    printf("  user_va=0x%016llx span=%llu touch_offset=%llu touch_len=%llu\n",
           (unsigned long long)req->user_va,
           (unsigned long long)req->span_bytes,
           (unsigned long long)req->touch_offset,
           (unsigned long long)req->touch_len);
    printf("  pfn=0x%llx phys=0x%llx kernel_alias=0x%llx\n",
           (unsigned long long)req->pfn,
           (unsigned long long)req->phys_addr,
           (unsigned long long)req->kernel_alias_va);

    if (req->phys_addr != 0) {
        const uint64_t expected = req->phys_addr + k_known_board_va_pa_offset;
        printf("  expected_direct_map_alias(board_formula)=0x%llx\n",
               (unsigned long long)expected);
        if (req->kernel_alias_va == 0)
            printf("  [note] kernel did not expose a persistent direct-map alias; it may have used a temporary kmap path.\n");
        else if (expected == req->kernel_alias_va)
            printf("  [proof] returned kernel alias matches the board direct-map formula.\n");
        else
            printf("  [note] returned kernel alias does not match the current board formula; re-check direct-map constants.\n");
    }
}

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

static void summarize_samples(const uint64_t *samples, size_t n, struct latency_summary *out)
{
    uint64_t *sorted;
    long double sum = 0.0;

    if (!out)
        return;
    memset(out, 0, sizeof(*out));

    if (!samples || n == 0)
        return;

    sorted = (uint64_t *)malloc(n * sizeof(*sorted));
    if (!sorted)
        return;

    memcpy(sorted, samples, n * sizeof(*sorted));
    qsort(sorted, n, sizeof(*sorted), cmp_u64);
    for (size_t i = 0; i < n; i++)
        sum += (long double)sorted[i];

    out->min = sorted[0];
    out->max = sorted[n - 1];
    out->median = sorted[n / 2];
    out->p90 = sorted[(n * 9) / 10];
    out->mean = (double)(sum / (long double)n);
    free(sorted);
}

static void print_latency_summary(const char *name,
                                  const struct timer_ctx *timer,
                                  const struct latency_summary *s)
{
    if (!name || !s)
        return;

    if (timer && timer_has_scale(timer)) {
        printf("  %-18s min=%" PRIu64 " med=%" PRIu64 " p90=%" PRIu64 " max=%" PRIu64 " mean=%.2f ticks"
               " (med≈%.2f ns)\n",
               name,
               s->min,
               s->median,
               s->p90,
               s->max,
               s->mean,
               timer_ticks_to_ns(timer, s->median));
    } else {
        printf("  %-18s min=%" PRIu64 " med=%" PRIu64 " p90=%" PRIu64 " max=%" PRIu64 " mean=%.2f ticks\n",
               name,
               s->min,
               s->median,
               s->p90,
               s->max,
               s->mean);
    }
}

static void full_fence(void)
{
#ifdef __riscv
    asm volatile("fence rw, rw" ::: "memory");
#else
    asm volatile("" ::: "memory");
#endif
}

static uint64_t measure_byte_load(const struct timer_ctx *timer, volatile uint8_t *ptr)
{
    uint64_t t0;
    uint64_t t1;
    uint8_t v;

    if (!timer || !ptr)
        return 0;

    full_fence();
    t0 = timer_read(timer);
    v = *ptr;
    full_fence();
    t1 = timer_read(timer);
    g_probe_sink += v;
    return (t1 >= t0) ? (t1 - t0) : 0;
}

static void evict_with_buffer(volatile uint8_t *buf, size_t len)
{
    if (!buf || len == 0)
        return;

    for (int pass = 0; pass < 2; pass++) {
        for (size_t i = 0; i < len; i += k_cacheline_bytes)
            g_probe_sink += buf[i];
    }
    full_fence();
}

static int run_kernel_touch_probe(int devfd, struct demo_alias_mapping *m, uint64_t offset)
{
    struct timer_ctx timer;
    volatile uint8_t *probe_ptr;
    uint8_t *evict_buf;
    uint64_t cold[k_probe_rounds];
    uint64_t hot[k_probe_rounds];
    uint64_t kernel_touch[k_probe_rounds];
    struct latency_summary cold_s;
    struct latency_summary hot_s;
    struct latency_summary kernel_s;
    int timer_rc;

    if (!m || !m->va1 || !m->va2 || offset >= m->page_sz)
        return -1;

    try_pin_cpu0();
    try_nice();
    try_realtime();

    timer_rc = timer_init_preferred(&timer, TIMER_RDCYCLE);
    if (timer_rc != 0)
        timer_rc = timer_init(&timer);
    if (timer_rc != 0) {
        printf("  [note] failed to initialize timer backend for probe latency measurement.\n");
        return -1;
    }

    evict_buf = (uint8_t *)mmap(NULL,
                                k_evict_bytes,
                                PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS,
                                -1,
                                0);
    if (evict_buf == MAP_FAILED) {
        printf("  [note] failed to allocate eviction buffer: %s\n", strerror(errno));
        timer_close(&timer);
        return -1;
    }
    memset(evict_buf, 0x5a, k_evict_bytes);

    probe_ptr = m->va2 + offset;
    printf("\nKernel-touch user probe:\n");
    printf("  timer_backend=%s ticks_per_sec=%llu rounds=%d\n",
           timer.name ? timer.name : "(unknown)",
           (unsigned long long)timer.ticks_per_sec,
           k_probe_rounds);

    for (size_t i = 0; i < k_probe_rounds; i++) {
        evict_with_buffer(evict_buf, k_evict_bytes);
        cold[i] = measure_byte_load(&timer, probe_ptr);
        hot[i] = measure_byte_load(&timer, probe_ptr);
    }

    for (size_t i = 0; i < k_probe_rounds; i++) {
        struct paper_ukpb_req req;
        const uint8_t pattern = (uint8_t)((i & 1u) ? 0xccu : 0x33u);

        evict_with_buffer(evict_buf, k_evict_bytes);

        paper_ukpb_req_init(&req, (uint64_t)(uintptr_t)m->va1, m->page_sz);
        req.touch_offset = offset;
        req.touch_len = 1;
        req.write_value = pattern;
        req.flags = PAPER_UKPB_F_TOUCH_WRITE;
        if (ioctl(devfd, PAPER_UKPB_IOC_TOUCH_USER_PAGE, &req) != 0) {
            printf("  [note] probe round %zu TOUCH_USER_PAGE failed: %s\n", i, strerror(errno));
            munmap(evict_buf, k_evict_bytes);
            timer_close(&timer);
            return -1;
        }
        if (req.status != PAPER_UKPB_STATUS_OK) {
            printf("  [note] probe round %zu TOUCH_USER_PAGE returned status=%d (%s)\n",
                   i,
                   req.status,
                   paper_ukpb_status_name(req.status));
            munmap(evict_buf, k_evict_bytes);
            timer_close(&timer);
            return -1;
        }

        kernel_touch[i] = measure_byte_load(&timer, probe_ptr);
        if (m->va2[offset] != pattern) {
            printf("  [note] probe round %zu saw wrong byte after kernel write: expected=0x%02x got=0x%02x\n",
                   i,
                   pattern,
                   m->va2[offset]);
            munmap(evict_buf, k_evict_bytes);
            timer_close(&timer);
            return -1;
        }
    }

    summarize_samples(cold, k_probe_rounds, &cold_s);
    summarize_samples(hot, k_probe_rounds, &hot_s);
    summarize_samples(kernel_touch, k_probe_rounds, &kernel_s);

    print_latency_summary("cold first-load", &timer, &cold_s);
    print_latency_summary("hot second-load", &timer, &hot_s);
    print_latency_summary("after kernel touch", &timer, &kernel_s);

    if (kernel_s.median <= cold_s.median && kernel_s.median <= hot_s.p90)
        printf("  [result] kernel touch leaves the shared line hot enough that user probe is clearly faster than cold access.\n");
    else
        printf("  [result] kernel touch still modifies the shared byte, but the latency separation is weak/noisy and needs more tuning.\n");

    munmap(evict_buf, k_evict_bytes);
    timer_close(&timer);
    return 0;
}

static int run_kernel_bridge_demo(const char *devnode, struct demo_alias_mapping *m)
{
    int devfd;
    struct paper_ukpb_req req;
    uint64_t offset = 384;

    if (!m || !m->va1 || !m->va2)
        return -1;

    printf("\nKernel-bridge demo:\n");
    printf("  device=%s\n", devnode ? devnode : k_default_bridge_device);
    printf("  这一步要求存在一个配套内核 bridge 设备；若设备不存在，下面会打印设计好的 ABI 约定。\n");

    devfd = open(devnode ? devnode : k_default_bridge_device, O_RDWR | O_CLOEXEC);
    if (devfd < 0) {
        printf("  [note] open bridge device failed: %s\n", strerror(errno));
        printf("  [design] 预期内核接口为 QUERY_USER_PAGE / TOUCH_USER_PAGE 两个 ioctl，ABI 在 paper_user_kernel_page_bridge.h。\n");
        printf("  [design] 用户态把 va1 交给内核，内核 pin 该页后即可回填 PFN/PA/kernel alias，并对同页做 touch。\n");
        return 0;
    }

    paper_ukpb_req_init(&req, (uint64_t)(uintptr_t)m->va1, m->page_sz);
    req.flags = PAPER_UKPB_F_RETURN_PFN |
                PAPER_UKPB_F_RETURN_PHYS |
                PAPER_UKPB_F_RETURN_KERNEL_ALIAS;
    if (ioctl(devfd, PAPER_UKPB_IOC_QUERY_USER_PAGE, &req) != 0) {
        printf("  [note] QUERY_USER_PAGE ioctl failed: %s\n", strerror(errno));
        close(devfd);
        return -1;
    }
    print_bridge_req("  query result:", &req);

    m->va1[offset] = 0x11;
    printf("  before kernel touch: va1[%llu]=0x%02x va2[%llu]=0x%02x\n",
           (unsigned long long)offset,
           m->va1[offset],
           (unsigned long long)offset,
           m->va2[offset]);

    paper_ukpb_req_init(&req, (uint64_t)(uintptr_t)m->va1, m->page_sz);
    req.touch_offset = offset;
    req.touch_len = 1;
    req.write_value = 0xcc;
    req.flags = PAPER_UKPB_F_TOUCH_WRITE |
                PAPER_UKPB_F_RETURN_PFN |
                PAPER_UKPB_F_RETURN_PHYS |
                PAPER_UKPB_F_RETURN_KERNEL_ALIAS;
    if (ioctl(devfd, PAPER_UKPB_IOC_TOUCH_USER_PAGE, &req) != 0) {
        printf("  [note] TOUCH_USER_PAGE ioctl failed: %s\n", strerror(errno));
        close(devfd);
        return -1;
    }
    print_bridge_req("  touch result:", &req);

    printf("  after kernel touch : va1[%llu]=0x%02x va2[%llu]=0x%02x\n",
           (unsigned long long)offset,
           m->va1[offset],
           (unsigned long long)offset,
           m->va2[offset]);
    printf("  [goal] 如果内核 bridge 正确实现，这里 va2[%llu] 应能看到内核刚写入的 0xcc。\n",
           (unsigned long long)offset);

    if (run_kernel_touch_probe(devfd, m, offset) != 0) {
        printf("  [note] kernel-touch latency probe did not complete cleanly.\n");
        close(devfd);
        return -1;
    }

    close(devfd);
    return 0;
}

static void usage(const char *prog)
{
    fprintf(stderr,
            "usage:\n"
            "  %s                 # run basic alias + pagemap demo\n"
            "  %s kernel [dev]    # additionally try the user<->kernel bridge ioctl design\n",
            prog,
            prog);
}

int main(int argc, char **argv)
{
    struct demo_alias_mapping mapping;
    int want_kernel_bridge = 0;
    const char *devnode = k_default_bridge_device;
    int rc = 0;

    if (argc >= 2) {
        if (strcmp(argv[1], "kernel") == 0) {
            want_kernel_bridge = 1;
            if (argc >= 3)
                devnode = argv[2];
        } else if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
            usage(argv[0]);
            return 0;
        } else {
            usage(argv[0]);
            return 1;
        }
    }

    if (demo_alias_mapping_init(&mapping) != 0) {
        fprintf(stderr, "failed to initialize alias mapping demo: %s\n", strerror(errno));
        demo_alias_mapping_destroy(&mapping);
        return 1;
    }

    if (run_alias_demo(&mapping) != 0)
        rc = 1;

    if (want_kernel_bridge && run_kernel_bridge_demo(devnode, &mapping) != 0)
        rc = 1;

    demo_alias_mapping_destroy(&mapping);
    return rc;
}
