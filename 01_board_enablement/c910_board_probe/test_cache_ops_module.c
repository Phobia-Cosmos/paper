#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include "cache_ops/cache_ops.h"

static int fd = -1;

static int test_ioctl(const char *name, unsigned int cmd, unsigned long arg)
{
    printf("%-30s ", name);
    fflush(stdout);
    int ret = ioctl(fd, cmd, arg);
    if (ret == 0)
        printf("OK\n");
    else
        printf("FAIL (errno=%d: %s)\n", errno, strerror(errno));
    return ret;
}

static int test_ioctl_addr(const char *name, unsigned int cmd, unsigned long addr)
{
    unsigned long in = addr;

    printf("%-30s ", name);
    fflush(stdout);
    int ret = ioctl(fd, cmd, &in);
    if (ret == 0)
        printf("OK\n");
    else
        printf("FAIL (errno=%d: %s)\n", errno, strerror(errno));
    return ret;
}

static int get_phys_addr(void *va, unsigned long *pa_out)
{
    int pagemap = open("/proc/self/pagemap", O_RDONLY);
    if (pagemap < 0)
        return -1;

    uint64_t entry = 0;
    size_t page_size = (size_t)sysconf(_SC_PAGESIZE);
    off_t offset = ((uintptr_t)va / page_size) * sizeof(entry);
    if (pread(pagemap, &entry, sizeof(entry), offset) != sizeof(entry)) {
        close(pagemap);
        return -1;
    }
    close(pagemap);

    if (!(entry & (1ULL << 63)))
        return -1;

    unsigned long pfn = entry & ((1ULL << 55) - 1);
    *pa_out = (pfn << 12) | ((uintptr_t)va & (page_size - 1));
    return 0;
}

static void dummy_fn(void)
{
    asm volatile("" ::: "memory");
}

int main(void)
{
    printf("cache_ops kernel module test\n\n");
    fd = open("/dev/cache_ops", O_RDWR);
    if (fd < 0) {
        perror("open /dev/cache_ops");
        return 1;
    }

    printf("=== D-Cache Global ===\n");
    test_ioctl("DCACHE.CALL (writeback)",  CACHE_OP_DCACHE_CALL,  0);
    test_ioctl("DCACHE.CIALL (wb+inv)",    CACHE_OP_DCACHE_CIALL, 0);
    test_ioctl("DCACHE.IALL (call+iall)",  CACHE_OP_DCACHE_IALL,  0);

    printf("\n=== D-Cache VA-based ===\n");
    void *buf = NULL;
    if (posix_memalign(&buf, 64, 4096) != 0 || !buf) {
        fprintf(stderr, "posix_memalign failed\n");
    } else {
        memset(buf, 0, 4096);
        unsigned long va = (unsigned long)buf;
        test_ioctl_addr("DCACHE.CVA",   CACHE_OP_DCACHE_CVA,   va);
        test_ioctl_addr("DCACHE.IVA",   CACHE_OP_DCACHE_IVA,   va);
        test_ioctl_addr("DCACHE.CIVA",  CACHE_OP_DCACHE_CIVA,  va);
        test_ioctl_addr("DCACHE.CVAL1", CACHE_OP_DCACHE_CVAL1, va);
        free(buf);
    }

    printf("\n=== D-Cache PA-based ===\n");
    buf = NULL;
    if (posix_memalign(&buf, 64, 4096) == 0 && buf) {
        memset(buf, 0, 4096);
        unsigned long pa = 0;
        if (get_phys_addr(buf, &pa) == 0) {
            test_ioctl_addr("DCACHE.CPA",  CACHE_OP_DCACHE_CPA,  pa);
            test_ioctl_addr("DCACHE.IPA",  CACHE_OP_DCACHE_IPA,  pa);
            test_ioctl_addr("DCACHE.CIPA", CACHE_OP_DCACHE_CIPA, pa);
        } else {
            printf("PA translate unavailable, skipping\n");
        }
        free(buf);
    }

    printf("\n=== I-Cache Global ===\n");
    test_ioctl("ICACHE.IALL",  CACHE_OP_ICACHE_IALL,  0);
    test_ioctl("ICACHE.IALLS", CACHE_OP_ICACHE_IALLS, 0);

    printf("\n=== I-Cache VA/PA ===\n");
    unsigned long iva = (unsigned long)&dummy_fn;
    test_ioctl_addr("ICACHE.IVA", CACHE_OP_ICACHE_IVA, iva);

    unsigned long ipa = 0;
    if (get_phys_addr((void *)iva, &ipa) == 0)
        test_ioctl_addr("ICACHE.IPA", CACHE_OP_ICACHE_IPA, ipa);
    else
        printf("ICACHE.IPA: SKIP (no PA)\n");

    printf("\n=== L2 Cache Global ===\n");
    test_ioctl("L2CACHE.CALL (writeback)",  CACHE_OP_L2CACHE_CALL,  0);
    test_ioctl("L2CACHE.CIALL (wb+inv)",    CACHE_OP_L2CACHE_CIALL, 0);
    test_ioctl("L2CACHE.IALL (call+iall)",  CACHE_OP_L2CACHE_IALL,  0);

    printf("\nAll global cache ops completed!\n");
    close(fd);
    return 0;
}
