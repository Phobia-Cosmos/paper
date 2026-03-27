#define _GNU_SOURCE

#include "nonbranch_train_if_runtime.h"

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * This file tests the "train non-branch -> victim direct jump" case.
 *
 * A is a non-branch instruction placed at the end of an I-cache line.
 * B is a direct `jal x0, target` placed at the same page offset and the same
 * line offset as A. If the frontend reuses A's non-branch semantics for B,
 * it may continue fetching the fall-through line after B even though B is an
 * architectural taken jump.
 *
 * Therefore the observation target is not B's real jump target. The probe is
 * the fall-through block immediately after B, and we place B at byte offset 60
 * of a 64-byte line so the fall-through starts on the next line.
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
".global train_nonbranch_source_direct\n"
"train_nonbranch_source_direct:\n"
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
".global victim_direct_source\n"
"victim_direct_source:\n"
"jal x0, victim_direct_target\n"
".global victim_direct_fallthrough_probe\n"
"victim_direct_fallthrough_probe:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
"addi a0, a0, 23\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_direct_target\n"
"victim_direct_target:\n"
".rept 8\n"
"addi a0, a0, 29\n"
"addi a0, a0, 31\n"
".endr\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_nonbranch_source_direct(uint64_t x);
extern uint64_t victim_direct_source(uint64_t x);
extern uint64_t victim_direct_fallthrough_probe(uint64_t x);
extern uint64_t victim_direct_target(uint64_t x);

static const struct nonbranch_train_if_case g_case = {
    .name = "train_nonbranch_victim_direct_fallthrough_if",
    .title = "Non-branch Train -> Direct JAL Victim",
    .train_note = "A is non-branch at line end; repeated execution should teach 'no branch here' semantics",
    .victim_note = "B is `jal x0, target` at the same low VA bits as A",
    .probe_note = "Probe the fall-through line after B; if attack < control, B was transiently treated as non-branch",
    .train_entry = train_nonbranch_source_direct,
    .victim_entry = victim_direct_source,
    .probe_entry = victim_direct_fallthrough_probe,
    .train_source = train_nonbranch_source_direct,
    .victim_entry_addr = victim_direct_source,
    .victim_source = victim_direct_source,
    .victim_arch_target = victim_direct_target,
    .probe_target = victim_direct_fallthrough_probe,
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
