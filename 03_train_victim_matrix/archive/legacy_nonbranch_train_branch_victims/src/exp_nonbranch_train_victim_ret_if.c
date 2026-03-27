#define _GNU_SOURCE

#include "nonbranch_train_if_runtime.h"

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * This file tests the "train non-branch -> victim ret" case.
 *
 * The victim source is a bare `ret` (`jalr x0, x1, 0`) placed at line offset 60.
 * Architecturally, the call into this function sets `x1` and the `ret` returns to
 * the caller immediately, so the fall-through line after the `ret` is dead on the
 * architectural path. If non-branch training is reused, that fall-through line may
 * still be fetched transiently.
 */

#define PROBE_BODY_GROUPS 16
#define PROBE_BODY_INSNS (PROBE_BODY_GROUPS * 4)
#define PROBE_BODY_BYTES (PROBE_BODY_INSNS * 4)
#define LINE_END_NOP_INSNS 15
#define STR1(x) #x
#define STR(x) STR1(x)

__asm__(
".text\n"
".option push\n"
".option norvc\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_nonbranch_source_ret\n"
"train_nonbranch_source_ret:\n"
"addi a0, a0, 1\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 3\n"
"addi a0, a0, 5\n"
"addi a0, a0, 7\n"
"addi a0, a0, 11\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ret_source\n"
"victim_ret_source:\n"
"jalr x0, x1, 0\n"
".global victim_ret_fallthrough_probe\n"
"victim_ret_fallthrough_probe:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
"addi a0, a0, 23\n"
".endr\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_nonbranch_source_ret(uint64_t x);
extern uint64_t victim_ret_source(uint64_t x);
extern uint64_t victim_ret_fallthrough_probe(uint64_t x);

static const struct nonbranch_train_if_case g_case = {
    .name = "train_nonbranch_victim_ret_fallthrough_if",
    .title = "Non-branch Train -> RET Victim",
    .train_note = "A is non-branch at line end and should bias the frontend toward sequential fetch",
    .victim_note = "B is a `ret`; architecturally it returns to the caller and never executes its own fall-through",
    .probe_note = "Probe the line after the `ret`; any speedup indicates straight-line fetch beyond the return",
    .train_entry = train_nonbranch_source_ret,
    .victim_entry = victim_ret_source,
    .probe_entry = victim_ret_fallthrough_probe,
    .train_source = train_nonbranch_source_ret,
    .victim_entry_addr = victim_ret_source,
    .victim_source = victim_ret_source,
    .victim_arch_target = NULL,
    .probe_target = victim_ret_fallthrough_probe,
    .victim_arch_target_note = "architectural target is the caller return address in x1",
    .probe_bytes = PROBE_BODY_BYTES,
};

int main(int argc, char **argv)
{
    return nonbranch_train_if_run(&g_case, argc, argv);
}

#else

#include <stdio.h>

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
