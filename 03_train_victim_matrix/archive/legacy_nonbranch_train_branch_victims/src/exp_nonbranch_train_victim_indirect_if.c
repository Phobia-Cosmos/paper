#define _GNU_SOURCE

#include "nonbranch_train_if_runtime.h"

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * This file tests the "train non-branch -> victim indirect jump" case.
 *
 * The victim branch source of interest is the final `jalr x0, t0, 0` at line
 * offset 60. The victim entry computes `t0 = victim_indirect_target` first and
 * then falls into that source instruction. If the frontend keeps A's non-branch
 * semantics, it may continue into the fall-through line after the `jalr`.
 */

#define PROBE_BODY_GROUPS 16
#define PROBE_BODY_INSNS (PROBE_BODY_GROUPS * 4)
#define PROBE_BODY_BYTES (PROBE_BODY_INSNS * 4)
#define LINE_END_NOP_INSNS 15
#define INDIRECT_PREP_NOP_INSNS 13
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
".global train_nonbranch_source_indirect\n"
"train_nonbranch_source_indirect:\n"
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
".global victim_indirect_entry\n"
"victim_indirect_entry:\n"
"1: auipc t0, %pcrel_hi(victim_indirect_target)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(INDIRECT_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source\n"
"victim_indirect_source:\n"
"jalr x0, t0, 0\n"
".global victim_indirect_fallthrough_probe\n"
"victim_indirect_fallthrough_probe:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
"addi a0, a0, 23\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_target\n"
"victim_indirect_target:\n"
".rept 8\n"
"addi a0, a0, 29\n"
"addi a0, a0, 31\n"
".endr\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_nonbranch_source_indirect(uint64_t x);
extern uint64_t victim_indirect_entry(uint64_t x);
extern uint64_t victim_indirect_source(uint64_t x);
extern uint64_t victim_indirect_fallthrough_probe(uint64_t x);
extern uint64_t victim_indirect_target(uint64_t x);

static const struct nonbranch_train_if_case g_case = {
    .name = "train_nonbranch_victim_indirect_fallthrough_if",
    .title = "Non-branch Train -> Indirect JALR Victim",
    .train_note = "A is non-branch at line end; repeated execution should suppress branch-source semantics",
    .victim_note = "B is the final `jalr x0, t0, 0`; entry code only prepares t0 and is not the predictor source of interest",
    .probe_note = "Probe the fall-through line after the indirect branch source",
    .train_entry = train_nonbranch_source_indirect,
    .victim_entry = victim_indirect_entry,
    .probe_entry = victim_indirect_fallthrough_probe,
    .train_source = train_nonbranch_source_indirect,
    .victim_entry_addr = victim_indirect_entry,
    .victim_source = victim_indirect_source,
    .victim_arch_target = victim_indirect_target,
    .probe_target = victim_indirect_fallthrough_probe,
    .victim_arch_target_note = NULL,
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
