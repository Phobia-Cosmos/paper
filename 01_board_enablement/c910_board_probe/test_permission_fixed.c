#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <setjmp.h>

/*
 * Verified encodings from: as + objdump with .option arch, +xtheadcmo
 *
 * Global (rs1=x0):
 *   th.dcache.call     = 0x0010000b    th.dcache.ciall    = 0x0030000b
 *   th.dcache.iall     = 0x0020000b    th.icache.iall     = 0x0100000b
 *   th.icache.ialls    = 0x0110000b    th.l2cache.call    = 0x0150000b
 *   th.l2cache.ciall   = 0x0170000b    th.l2cache.iall    = 0x0160000b
 *
 * With rs1=a0 (x10):
 *   th.dcache.cva  a0  = 0x0255000b    th.dcache.iva  a0  = 0x0265000b
 *   th.dcache.civa a0  = 0x0275000b    th.dcache.cval1 a0 = 0x0245000b
 *   th.dcache.cpa  a0  = 0x0295000b    th.dcache.ipa  a0  = 0x02a5000b
 *   th.dcache.cipa a0  = 0x02b5000b    th.icache.iva  a0  = 0x0305000b
 *   th.icache.ipa  a0  = 0x0385000b
 */

static sigjmp_buf jump_buffer;
static volatile int signal_received = 0;

void fault_handler(int sig) {
    signal_received = sig;
    siglongjmp(jump_buffer, 1);
}

#define TEST_INST(name, code, expected) do { \
    printf("%-30s ", name ":"); \
    fflush(stdout); \
    struct sigaction sa, old_ill, old_segv; \
    sa.sa_handler = fault_handler; \
    sigemptyset(&sa.sa_mask); \
    sa.sa_flags = 0; \
    sigaction(SIGILL, &sa, &old_ill); \
    sigaction(SIGSEGV, &sa, &old_segv); \
    signal_received = 0; \
    if (sigsetjmp(jump_buffer, 1) == 0) { \
        asm volatile(".word " code ::: "memory"); \
        printf("OK (UserMode)"); \
    } else { \
        if (signal_received == SIGILL) \
            printf("FAIL (Illegal Inst)"); \
        else if (signal_received == SIGSEGV) \
            printf("FAIL (SegFault)"); \
        else \
            printf("FAIL (Signal %d)", signal_received); \
    } \
    sigaction(SIGILL, &old_ill, NULL); \
    sigaction(SIGSEGV, &old_segv, NULL); \
    printf("  [expect: %s]\n", expected); \
} while(0)

int main() {
    printf("=============================================================\n");
    printf("C910 Cache Instructions Permission Test (Correct Encodings)\n");
    printf("Board: Meles (T-Head C910)\n");
    printf("=============================================================\n\n");

    printf("=== Standard RISC-V Instructions ===\n");
    TEST_INST("nop",       "0x00000013", "U-mode OK");
    TEST_INST("fence",     "0x0000000f", "U-mode OK");
    TEST_INST("fence.i",   "0x0000100f", "U-mode OK");

    printf("\n=== D-Cache: Global Operations ===\n");
    TEST_INST("DCACHE.CALL",  "0x0010000b", "S/M-mode");
    TEST_INST("DCACHE.IALL",  "0x0020000b", "S/M-mode");
    TEST_INST("DCACHE.CIALL", "0x0030000b", "S/M-mode");

    printf("\n=== D-Cache: VA-based (rs1=x0, addr=0) ===\n");
    TEST_INST("DCACHE.CVA(0)",   "0x0250000b", "S/M-mode");
    TEST_INST("DCACHE.IVA(0)",   "0x0260000b", "S/M-mode");
    TEST_INST("DCACHE.CIVA(0)",  "0x0270000b", "U(ucme=1)");
    TEST_INST("DCACHE.CVAL1(0)", "0x0240000b", "U(ucme=1)");

    printf("\n=== D-Cache: PA-based (rs1=x0, addr=0) ===\n");
    TEST_INST("DCACHE.CPA(0)",  "0x0290000b", "S/M-mode");
    TEST_INST("DCACHE.IPA(0)",  "0x02a0000b", "S/M-mode");
    TEST_INST("DCACHE.CIPA(0)", "0x02b0000b", "S/M-mode");

    printf("\n=== I-Cache Operations ===\n");
    TEST_INST("ICACHE.IALL",    "0x0100000b", "S/M-mode");
    TEST_INST("ICACHE.IALLS",   "0x0110000b", "S/M-mode");
    TEST_INST("ICACHE.IVA(0)",  "0x0300000b", "U(ucme=1)");
    TEST_INST("ICACHE.IPA(0)",  "0x0380000b", "S/M-mode");

    printf("\n=== L2 Cache Operations ===\n");
    TEST_INST("L2CACHE.CALL",  "0x0150000b", "S/M-mode");
    TEST_INST("L2CACHE.IALL",  "0x0160000b", "S/M-mode");
    TEST_INST("L2CACHE.CIALL", "0x0170000b", "S/M-mode");

    printf("\n=== CSR Read (Privileged) ===\n");
    TEST_INST("csrr sstatus",  "0x10002073", "S-mode");
    TEST_INST("csrr mstatus",  "0x30002073", "M-mode");
    TEST_INST("csrr mxstatus", "0x7c002073", "M-mode");

    printf("\n=============================================================\n");
    printf("Legend:\n");
    printf("  OK (UserMode)       = works in User mode\n");
    printf("  FAIL (Illegal Inst) = needs higher privilege\n");
    printf("  FAIL (SegFault)     = address fault\n");
    printf("=============================================================\n");

    return 0;
}
