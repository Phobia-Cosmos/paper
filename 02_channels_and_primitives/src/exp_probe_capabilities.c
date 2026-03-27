#include "timer_backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>

static long read_long_from_file(const char *path, long fallback)
{
    FILE *fp;
    char buf[128];

    fp = fopen(path, "r");
    if (!fp)
        return fallback;

    if (!fgets(buf, sizeof(buf), fp)) {
        fclose(fp);
        return fallback;
    }

    fclose(fp);
    return strtol(buf, NULL, 10);
}

static void print_counter_probe(void)
{
    uint64_t a = 0;
    uint64_t b = 0;

    if (timer_backend_probe_rdcycle(&a, &b) == 0)
        printf("rdcycle   : ok via perf+mmap (%llu -> %llu, delta=%llu)\n",
               (unsigned long long)a,
               (unsigned long long)b,
               (unsigned long long)(b - a));
    else
        printf("rdcycle   : not available via perf+mmap direct-read path\n");

    if (timer_backend_probe_rdinstret(&a, &b) == 0)
        printf("rdinstret : ok via perf+mmap (%llu -> %llu, delta=%llu)\n",
               (unsigned long long)a,
               (unsigned long long)b,
               (unsigned long long)(b - a));
    else
        printf("rdinstret : not available via perf+mmap direct-read path\n");

    if (timer_backend_probe_rdtime(&a, &b) == 0)
        printf("rdtime    : ok direct CSR (%llu -> %llu, delta=%llu)\n",
               (unsigned long long)a,
               (unsigned long long)b,
               (unsigned long long)(b - a));
    else
        printf("rdtime    : not available as direct CSR\n");
}

int main(void)
{
    struct utsname uts;
    struct timer_ctx timer;
    long perf_paranoid;
    long kptr_restrict;
    long dmesg_restrict;

    memset(&timer, 0, sizeof(timer));

    // uname() 用来从内核读取当前系统名/版本/架构，把 capability probe 的结果绑定到具体运行环境上，避免后续混淆不同板子/内核。
    if (uname(&uts) == 0) {
        printf("kernel    : %s %s %s\n", uts.sysname, uts.release, uts.machine);
    }

    perf_paranoid = read_long_from_file("/proc/sys/kernel/perf_event_paranoid", 999);
    // 这里顺手读取 kptr_restrict/dmesg_restrict，不是因为本实验直接依赖 KPTR，而是把当前内核硬化状态一起打印出来，便于解释 perf/调试可见性差异。
    kptr_restrict = read_long_from_file("/proc/sys/kernel/kptr_restrict", 999);
    dmesg_restrict = read_long_from_file("/proc/sys/kernel/dmesg_restrict", 999);

    printf("paranoid  : perf_event_paranoid=%ld\n", perf_paranoid);
    printf("hardening : kptr_restrict=%ld dmesg_restrict=%ld\n",
           kptr_restrict, dmesg_restrict);

    print_counter_probe();

    if (timer_init(&timer) == 0)
        printf("timer     : selected backend=%s\n", timer.name);
    else
        printf("timer     : init failed\n");

    timer_close(&timer);
    return 0;
}
