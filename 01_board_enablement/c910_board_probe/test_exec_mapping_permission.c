#define _GNU_SOURCE

#include <errno.h>
#include <inttypes.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static sigjmp_buf g_jmpbuf;
static volatile sig_atomic_t g_last_sig;
static volatile sig_atomic_t g_last_si_code;
static volatile uintptr_t g_last_si_addr;

static const char *segv_code_name(int code)
{
    switch (code) {
    case SEGV_MAPERR:
        return "SEGV_MAPERR";
    case SEGV_ACCERR:
        return "SEGV_ACCERR";
#ifdef SEGV_BNDERR
    case SEGV_BNDERR:
        return "SEGV_BNDERR";
#endif
#ifdef SEGV_PKUERR
    case SEGV_PKUERR:
        return "SEGV_PKUERR";
#endif
    default:
        return "SEGV_<other>";
    }
}

static void fault_handler(int sig, siginfo_t *info, void *uctx)
{
    (void)uctx;
    g_last_sig = sig;
    g_last_si_code = info ? info->si_code : 0;
    g_last_si_addr = info ? (uintptr_t)info->si_addr : 0;
    siglongjmp(g_jmpbuf, 1);
}

static void install_handlers(struct sigaction *old_segv, struct sigaction *old_ill)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = fault_handler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGSEGV, &sa, old_segv) != 0) {
        perror("sigaction(SIGSEGV)");
        exit(1);
    }
    if (sigaction(SIGILL, &sa, old_ill) != 0) {
        perror("sigaction(SIGILL)");
        exit(1);
    }
}

static void restore_handlers(const struct sigaction *old_segv,
                             const struct sigaction *old_ill)
{
    if (sigaction(SIGSEGV, old_segv, NULL) != 0) {
        perror("restore SIGSEGV handler");
        exit(1);
    }
    if (sigaction(SIGILL, old_ill, NULL) != 0) {
        perror("restore SIGILL handler");
        exit(1);
    }
}

static void dump_maps_line(void *addr)
{
    FILE *fp;
    char line[512];
    uintptr_t target = (uintptr_t)addr;
    int found = 0;

    fp = fopen("/proc/self/maps", "r");
    if (!fp) {
        perror("fopen(/proc/self/maps)");
        return;
    }

    while (fgets(line, sizeof(line), fp)) {
        unsigned long start, end;
        char perms[8];

        if (sscanf(line, "%lx-%lx %7s", &start, &end, perms) == 3) {
            if (target >= (uintptr_t)start && target < (uintptr_t)end) {
                printf("maps    : %s", line);
                found = 1;
                break;
            }
        }
    }

    if (!found)
        printf("maps    : <no mapping covers %p>\n", addr);

    fclose(fp);
}

static void probe_mincore(void *page, size_t page_sz)
{
    unsigned char vec = 0;
    int rc = mincore(page, page_sz, &vec);

    if (rc == 0)
        printf("mincore : present/resident bit=%u\n", vec & 1u);
    else
        printf("mincore : failed, errno=%d (%s)\n", errno, strerror(errno));
}

static void write_ret_stub(void *page)
{
    /*
     * RISC-V little-endian:
     *   ret == jalr x0, x1, 0 == 0x00008067
     */
    const uint32_t ret_insn = 0x00008067u;
    memcpy(page, &ret_insn, sizeof(ret_insn));
    __builtin___clear_cache((char *)page, (char *)page + sizeof(ret_insn));
}

__attribute__((noinline)) static void call_target(void *addr)
{
    void (*fn)(void) = (void (*)(void))addr;
    fn();
}

static void report_signal_result(const char *label)
{
    if (g_last_sig == 0) {
        printf("result  : %s executed and returned normally\n", label);
        return;
    }

    if (g_last_sig == SIGSEGV) {
        printf("result  : SIGSEGV, si_code=%d (%s), si_addr=%p\n",
               g_last_si_code, segv_code_name(g_last_si_code),
               (void *)g_last_si_addr);
        return;
    }

    if (g_last_sig == SIGILL) {
        printf("result  : SIGILL, si_code=%d, si_addr=%p\n",
               g_last_si_code, (void *)g_last_si_addr);
        return;
    }

    printf("result  : signal=%d, si_code=%d, si_addr=%p\n",
           g_last_sig, g_last_si_code, (void *)g_last_si_addr);
}

static int try_execute(void *target)
{
    g_last_sig = 0;
    g_last_si_code = 0;
    g_last_si_addr = 0;

    if (sigsetjmp(g_jmpbuf, 1) == 0) {
        call_target(target);
        return 0;
    }

    return -1;
}

static void run_unmapped_case(size_t page_sz)
{
    void *page = mmap(NULL, page_sz, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (page == MAP_FAILED) {
        perror("mmap(unmapped case)");
        exit(1);
    }

    write_ret_stub(page);

    if (munmap(page, page_sz) != 0) {
        perror("munmap(unmapped case)");
        exit(1);
    }

    printf("target  : %p (previously mapped page, now munmap'ed)\n", page);
    dump_maps_line(page);
    probe_mincore(page, page_sz);
    (void)try_execute(page);
    report_signal_result("unmapped target");
    printf("expect  : SIGSEGV + SEGV_MAPERR\n");
}

static void run_mapped_noexec_case(size_t page_sz)
{
    void *page = mmap(NULL, page_sz, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (page == MAP_FAILED) {
        perror("mmap(mapped-noexec case)");
        exit(1);
    }

    write_ret_stub(page);

    if (mprotect(page, page_sz, PROT_READ) != 0) {
        perror("mprotect(PROT_READ)");
        exit(1);
    }

    printf("target  : %p (mapped, readable, non-executable)\n", page);
    dump_maps_line(page);
    probe_mincore(page, page_sz);
    (void)try_execute(page);
    report_signal_result("mapped non-exec target");
    printf("expect  : SIGSEGV + SEGV_ACCERR\n");

    if (munmap(page, page_sz) != 0) {
        perror("munmap(mapped-noexec case)");
        exit(1);
    }
}

static void run_mapped_exec_case(size_t page_sz)
{
    void *page = mmap(NULL, page_sz, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (page == MAP_FAILED) {
        perror("mmap(mapped-exec case)");
        exit(1);
    }

    write_ret_stub(page);

    if (mprotect(page, page_sz, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect(PROT_READ | PROT_EXEC)");
        exit(1);
    }

    __builtin___clear_cache((char *)page, (char *)page + 4);

    printf("target  : %p (mapped, executable)\n", page);
    dump_maps_line(page);
    probe_mincore(page, page_sz);
    (void)try_execute(page);
    report_signal_result("mapped exec target");
    printf("expect  : normal return without signal\n");

    if (munmap(page, page_sz) != 0) {
        perror("munmap(mapped-exec case)");
        exit(1);
    }
}

int main(void)
{
    struct sigaction old_segv, old_ill;
    long page_sz = sysconf(_SC_PAGESIZE);

    if (page_sz <= 0) {
        fprintf(stderr, "sysconf(_SC_PAGESIZE) failed\n");
        return 1;
    }

    install_handlers(&old_segv, &old_ill);

    printf("=============================================================\n");
    printf("Mapped / Executable / Unmapped Direct-Execution Probe\n");
    printf("Platform : RISC-V Linux user space\n");
    printf("Page size: %ld bytes\n", page_sz);
    printf("Stub     : single 'ret' instruction (0x00008067)\n");
    printf("=============================================================\n\n");

    printf("[Case 1] Unmapped target\n");
    run_unmapped_case((size_t)page_sz);
    printf("\n");

    printf("[Case 2] Mapped but non-executable target\n");
    run_mapped_noexec_case((size_t)page_sz);
    printf("\n");

    printf("[Case 3] Mapped and executable target\n");
    run_mapped_exec_case((size_t)page_sz);
    printf("\n");

    restore_handlers(&old_segv, &old_ill);

    printf("Done.\n");
    return 0;
}
