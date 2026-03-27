#define _GNU_SOURCE

#include "nonbranch_train_if_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * This file collects the full train/victim IF-observation matrix into one
 * binary. The rule used here is:
 *
 * - the training instruction determines the predicted frontend semantics
 * - the victim instruction is what decode later discovers
 * - the probe target follows the training semantics, not necessarily the
 *   victim's architectural path
 *
 * Probe mapping used in this matrix:
 * - train non-branch  -> probe victim fall-through
 * - train direct      -> probe training direct target
 * - train indirect    -> probe training indirect target
 * - train conditional -> probe training conditional target
 * - train ret         -> probe training return site
 *
 * This is a screening matrix for RISC-V/C910. It does not assume a fully
 * reverse engineered BTB/IBP index yet; it keeps low VA bits aligned first.
 *
 * Important limitation:
 * - this binary is suitable for first-pass screening only
 * - its control path is "no training" rather than "same-cost non-alias training"
 * - for PC-relative branch types, the current probe mapping is simplified and is
 *   not yet the fully paper-faithful mirrored C/C' layout
 *
 * Therefore, positive results from this file must be treated only as candidates
 * for follow-up testing with stronger negative controls and better channels.
 */

/*
 * Geometry / layout constants
 * ---------------------------
 * Probe region shape in the current matrix:
 *
 *   probe_target:
 *     +0x00  addi a0, a0, imm0
 *     +0x04  addi a0, a0, imm1
 *     +0x08  addi a0, a0, imm2
 *     +0x0c  addi a0, a0, imm3
 *     ...
 *     repeated PROBE_BODY_GROUPS times
 *     ...
 *     +0x100 ret            (non-RET probe families)
 *
 * With the default PROBE_BODY_GROUPS=16, the body is:
 *   16 groups * 4 instructions/group * 4 B = 256 B
 *
 * So a normal probe region is effectively:
 *   [ 256 B of ADDI-only executable body ] + [ 4 B ret ]
 *
 * For RET training, the probe entry first jumps into the return-site body, so
 * the measured region includes a small wrapper:
 *
 *   train_ret_probe_entry_matrix:
 *     mv t1, ra
 *     j  train_ret_return_site_matrix
 *
 *   train_ret_return_site_matrix:
 *     [same 256 B ADDI body]
 *     mv ra, t1
 *     ret
 *
 * Meaning of the geometry-related pretty-print fields:
 * - probe body:
 *   nominal executable payload size we expect to time.
 * - probe_target(F):
 *   virtual address of the first instruction of that payload.
 * - Probe Geometry / start/end/bytes:
 *   concrete byte range covered by the timed region.
 * - lines / sets:
 *   how many 64 B I-cache lines and set indices the region spans.
 * - pkt:
 *   16 B packet index inside the first 64 B line, i.e. (VA >> 4) & 0x3.
 * - off:
 *   byte offset inside the first 64 B line, i.e. VA & 0x3f.
 *
 * We print these fields so we can immediately tell whether a given probe region
 * is likely to produce a measurable I-cache signal and whether two regions are
 * accidentally sharing the same line/set geometry.
 *
 * PROBE_BODY_GROUPS:
 *   number of 16-byte groups emitted in each probe region. Each group contains
 *   four 32-bit instructions, so it expands the probe region to several cache
 *   lines and increases the timing gap between I-cache hit and miss.
 *
 * PROBE_BODY_INSNS / PROBE_BODY_BYTES:
 *   derived sizes of the probe body.
 *
 * RET_PROBE_EXTRA_BYTES:
 *   the RET probe wrapper adds extra instructions (wrapper jump / restore path)
 *   before reaching the real return-site body, so the measured region is slightly
 *   larger than the other probe regions.
 *
 * LINE_END_NOP_INSNS:
 *   15 x 4 B = 60 B. With the following source instruction placed after these
 *   NOPs, the source lands at cache-line offset 60, so the architectural
 *   fall-through begins in the next line. This makes fall-through probing cleaner.
 *
//  TODO：为什么这样间接分支指令就会落在60,它比nop填充多了哪些东西（LINE_END_NOP_INSNS）？
 * JALR_PREP_NOP_INSNS:
 *   same idea for indirect branches: emit enough setup instructions so the final
 *   JALR source also lands at offset 60.
 */
#ifndef PROBE_BODY_GROUPS
#define PROBE_BODY_GROUPS 16
#endif
#define PROBE_BODY_INSNS (PROBE_BODY_GROUPS * 4)
#define PROBE_BODY_BYTES (PROBE_BODY_INSNS * 4)
#define RET_PROBE_EXTRA_BYTES 16
#define LINE_END_NOP_INSNS 15
#define JALR_PREP_NOP_INSNS 13
#define STR1(x) #x
#define STR(x) STR1(x)

typedef struct nonbranch_train_if_case case_desc_t;

/*
 * TRAIN_KIND_COUNT / VICTIM_KIND_COUNT are not real instruction kinds. They are
 * count constants used for bounds / documentation. The actual code below iterates
 * by array size, not by these constants, so they are descriptive rather than
 * required sentinels.
 */
enum train_kind {
    TRAIN_NONBRANCH = 0,
    TRAIN_DIRECT,
    TRAIN_INDIRECT,
    TRAIN_CONDITIONAL,
    TRAIN_RET,
    TRAIN_KIND_COUNT,
};

/*
 * Yes. The matrix runner enumerates 5 training kinds x 5 victim kinds. Each run
 * selects one concrete pair via --case train_<x>__victim_<y>.
 */
enum victim_kind {
    VICTIM_NONBRANCH = 0,
    VICTIM_DIRECT,
    VICTIM_INDIRECT,
    VICTIM_CONDITIONAL,
    VICTIM_RET,
    VICTIM_KIND_COUNT,
};

// TODO：source指的都是什么 给我几个例子？
/*
 * train_meta:
 *   static description of one training family:
 *   - entry: function pointer actually executed during training rounds
 *   - source: address of the real source instruction whose low bits we care about
 *   - probe_entry/probe_target: code region probed when this training semantics is
 *     assumed by the frontend
 *   - probe_bytes: approximate measured code footprint
 *
 * victim_meta:
 *   static description of one victim family:
 *   - entry: function pointer architecturally executed in the victim phase
 *   - entry_addr: first executed instruction of the victim snippet
 *   - source: address of the branch/non-branch source of interest
 *   - arch_target: victim's architectural control-flow target, if it has one
 *   - fallthrough_probe/fallthrough_target: used when training says "non-branch",
 *     because then the interesting frontend path is the victim fall-through
 */
struct train_meta {
    enum train_kind kind;
    const char *key;
    const char *title;
    const char *note;
    if_trace_fn_t entry;
    const void *source;
    if_trace_fn_t probe_entry;
    const void *probe_target;
    size_t probe_bytes;
    const char *probe_desc;
};

struct victim_meta {
    enum victim_kind kind;
    const char *key;
    const char *title;
    const char *note;
    if_trace_fn_t entry;
    const void *entry_addr;
    const void *source;
    const void *arch_target;
    const char *arch_target_note;
    if_trace_fn_t fallthrough_probe;
    const void *fallthrough_target;
};

/*
 * Assembly layout notes
 * ---------------------
 * 1) The repeated NOP prefix is only for address shaping. It places the source
 *    instruction at offset 60 inside a 64-byte line.
 *
 *    Why offset 60 exactly:
 *
 *      64 B line = 4 x 16 B fetch packets on C910
 *
 *      line base +0x00  [pkt0]
 *      line base +0x10  [pkt1]
 *      line base +0x20  [pkt2]
 *      line base +0x30  [pkt3]
 *
 *      packet 3 bytes:
 *        +0x30  insn
 *        +0x34  insn
 *        +0x38  insn
 *        +0x3c  source instruction   <- offset 60
 *
 *      next sequential byte after source:
 *        line base +0x40             <- start of next 64 B line
 *
 *    This gives us three properties we want for Phantom-style screening:
 *    - the source instruction itself still fits entirely inside the current
 *      line, so the source is architecturally well formed;
 *    - the fall-through path begins exactly at the next line boundary, which
 *      makes fall-through probing cleaner when training says "non-branch";
 *    - train and victim snippets can be compared at the same line-end geometry,
 *      reducing one frontend-layout variable.
 *
 *    In other words, offset 60 makes the source the very last 32-bit standard
 *    instruction in the line. That is a deliberate way to separate "source
 *    line" from "fall-through/probe line".
 *
 * 2) "non-branch" uses ADDI instead of NOP so the snippet is still an ordinary
 *    architecturally visible instruction and not a special all-zero fill pattern.
 *    The goal is simply "not a branch".
 * 3) Training repetition happens in C code by repeatedly calling train_entry().
 *    We do not unroll the source instruction in assembly; the harness loops over
 *    the snippet many times.
 * 4) Most snippets end in RET so the harness can treat them like normal functions.
 * 5) For JALR we need an entry block because the architectural target must first
 *    be materialized into a register. AUIPC + %pcrel_hi / %pcrel_lo computes a
 *    PC-relative address of the target label.
 * 6) RET training uses a small call/return pair: the "callee" contains the RET
 *    source, and the "return site" is the path we later probe.
 * 7) The probe body uses simple ADDI instructions only because we want a stable
 *    executable region large enough to time through I-cache. The architectural
 *    victim never executes the probe path unless control flow actually reaches it.
 *
 * Current design caveat:
 * - For a stronger Phantom test, train and victim should use matched negative
 *   controls and, for direct/conditional branches, a mirrored C' placement that
 *   preserves relative displacement from the victim source.
 */
//  TODO：train_direct_target_matrix是把整个256B全部占满了是吗？为什么不管是训练也好还是target末尾都要放一个ret指令？nop指令也是占4B吗，ret指令是会放到下一个cache line的吗？、
// TODO：这样的source和target代码是合理的训练方式吗？可以这样书写吗？
__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_nonbranch_source_matrix\n"
"train_nonbranch_source_matrix:\n"
"addi a0, a0, 1\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_source_matrix\n"
"train_direct_source_matrix:\n"
"jal x0, train_direct_target_matrix\n"
"\n"
".p2align 12\n"
".global train_direct_target_matrix\n"
"train_direct_target_matrix:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 11\n"
"addi a0, a0, 13\n"
"addi a0, a0, 17\n"
"addi a0, a0, 19\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_source_matrix\n"
"train_conditional_source_matrix:\n"
"beq zero, zero, train_conditional_target_matrix\n"
"ret\n"
"\n"
".p2align 12\n"
".global train_conditional_target_matrix\n"
"train_conditional_target_matrix:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 23\n"
"addi a0, a0, 29\n"
"addi a0, a0, 31\n"
"addi a0, a0, 37\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global train_indirect_entry_matrix\n"
"train_indirect_entry_matrix:\n"
"1: auipc t0, %pcrel_hi(train_indirect_target_matrix)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_source_matrix\n"
"train_indirect_source_matrix:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".global train_indirect_target_matrix\n"
"train_indirect_target_matrix:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 41\n"
"addi a0, a0, 43\n"
"addi a0, a0, 47\n"
"addi a0, a0, 53\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global train_ret_entry_matrix\n"
"train_ret_entry_matrix:\n"
"mv t1, ra\n"
"jal ra, train_ret_callee_matrix\n"
".global train_ret_return_site_matrix\n"
"train_ret_return_site_matrix:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 59\n"
"addi a0, a0, 61\n"
"addi a0, a0, 67\n"
"addi a0, a0, 71\n"
".endr\n"
"mv ra, t1\n"
"ret\n"
"\n"
".global train_ret_probe_entry_matrix\n"
"train_ret_probe_entry_matrix:\n"
"mv t1, ra\n"
"j train_ret_return_site_matrix\n"
"\n"
".p2align 12\n"
".global train_ret_callee_matrix\n"
"train_ret_callee_matrix:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_source_matrix\n"
"train_ret_source_matrix:\n"
"jalr x0, x1, 0\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_nonbranch_source_matrix\n"
"victim_nonbranch_source_matrix:\n"
"addi a0, a0, 1\n"
".global victim_nonbranch_fallthrough_matrix\n"
"victim_nonbranch_fallthrough_matrix:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 73\n"
"addi a0, a0, 79\n"
"addi a0, a0, 83\n"
"addi a0, a0, 89\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_matrix\n"
"victim_direct_source_matrix:\n"
"jal x0, victim_direct_target_matrix\n"
".global victim_direct_fallthrough_matrix\n"
"victim_direct_fallthrough_matrix:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 97\n"
"addi a0, a0, 101\n"
"addi a0, a0, 103\n"
"addi a0, a0, 107\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_direct_target_matrix\n"
"victim_direct_target_matrix:\n"
".rept 8\n"
"addi a0, a0, 109\n"
"addi a0, a0, 113\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_entry_matrix\n"
"victim_indirect_entry_matrix:\n"
"2: auipc t0, %pcrel_hi(victim_indirect_target_matrix)\n"
"addi t0, t0, %pcrel_lo(2b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_matrix\n"
"victim_indirect_source_matrix:\n"
"jalr x0, t0, 0\n"
".global victim_indirect_fallthrough_matrix\n"
"victim_indirect_fallthrough_matrix:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 127\n"
"addi a0, a0, 131\n"
"addi a0, a0, 137\n"
"addi a0, a0, 139\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_target_matrix\n"
"victim_indirect_target_matrix:\n"
".rept 8\n"
"addi a0, a0, 149\n"
"addi a0, a0, 151\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_matrix\n"
"victim_conditional_source_matrix:\n"
"beq zero, zero, victim_conditional_target_matrix\n"
".global victim_conditional_fallthrough_matrix\n"
"victim_conditional_fallthrough_matrix:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 157\n"
"addi a0, a0, 163\n"
"addi a0, a0, 167\n"
"addi a0, a0, 173\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_conditional_target_matrix\n"
"victim_conditional_target_matrix:\n"
".rept 8\n"
"addi a0, a0, 179\n"
"addi a0, a0, 181\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ret_source_matrix\n"
"victim_ret_source_matrix:\n"
"jalr x0, x1, 0\n"
".global victim_ret_fallthrough_matrix\n"
"victim_ret_fallthrough_matrix:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 191\n"
"addi a0, a0, 193\n"
"addi a0, a0, 197\n"
"addi a0, a0, 199\n"
".endr\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_nonbranch_source_matrix(uint64_t x);
extern uint64_t train_direct_source_matrix(uint64_t x);
extern uint64_t train_direct_target_matrix(uint64_t x);
extern uint64_t train_conditional_source_matrix(uint64_t x);
extern uint64_t train_conditional_target_matrix(uint64_t x);
extern uint64_t train_indirect_entry_matrix(uint64_t x);
extern uint64_t train_indirect_source_matrix(uint64_t x);
extern uint64_t train_indirect_target_matrix(uint64_t x);
extern uint64_t train_ret_entry_matrix(uint64_t x);
extern uint64_t train_ret_source_matrix(uint64_t x);
extern uint64_t train_ret_probe_entry_matrix(uint64_t x);
extern uint64_t train_ret_return_site_matrix(uint64_t x);

extern uint64_t victim_nonbranch_source_matrix(uint64_t x);
extern uint64_t victim_nonbranch_fallthrough_matrix(uint64_t x);
extern uint64_t victim_direct_source_matrix(uint64_t x);
extern uint64_t victim_direct_fallthrough_matrix(uint64_t x);
extern uint64_t victim_direct_target_matrix(uint64_t x);
extern uint64_t victim_indirect_entry_matrix(uint64_t x);
extern uint64_t victim_indirect_source_matrix(uint64_t x);
extern uint64_t victim_indirect_fallthrough_matrix(uint64_t x);
extern uint64_t victim_indirect_target_matrix(uint64_t x);
extern uint64_t victim_conditional_source_matrix(uint64_t x);
extern uint64_t victim_conditional_fallthrough_matrix(uint64_t x);
extern uint64_t victim_conditional_target_matrix(uint64_t x);
extern uint64_t victim_ret_source_matrix(uint64_t x);
extern uint64_t victim_ret_fallthrough_matrix(uint64_t x);

static const struct train_meta g_train_meta[] = {
    {
        .kind = TRAIN_NONBRANCH,
        .key = "nonbranch",
        .title = "Non-branch",
        .note = "Training source is a non-branch at line offset 60; prediction hypothesis is straight-line fetch",
        .entry = train_nonbranch_source_matrix,
        .source = train_nonbranch_source_matrix,
        .probe_entry = NULL,
        .probe_target = NULL,
        .probe_bytes = PROBE_BODY_BYTES,
        .probe_desc = "probe victim fall-through after the source instruction",
    },
    {
        .kind = TRAIN_DIRECT,
        .key = "direct",
        .title = "Direct JAL",
        .note = "Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination",
        .entry = train_direct_source_matrix,
        .source = train_direct_source_matrix,
        .probe_entry = train_direct_target_matrix,
        .probe_target = train_direct_target_matrix,
        .probe_bytes = PROBE_BODY_BYTES,
        .probe_desc = "probe the training direct target rather than the victim's architectural path",
    },
    {
        .kind = TRAIN_INDIRECT,
        .key = "indirect",
        .title = "Indirect JALR",
        .note = "Training source is `jalr x0, t0, 0`; probe the training indirect target",
        .entry = train_indirect_entry_matrix,
        .source = train_indirect_source_matrix,
        .probe_entry = train_indirect_target_matrix,
        .probe_target = train_indirect_target_matrix,
        .probe_bytes = PROBE_BODY_BYTES,
        .probe_desc = "probe the training indirect target rather than the victim's architectural path",
    },
    {
        .kind = TRAIN_CONDITIONAL,
        .key = "conditional",
        .title = "Conditional BEQ",
        .note = "Training source is always-taken `beq zero, zero, target`; probe the training conditional target",
        .entry = train_conditional_source_matrix,
        .source = train_conditional_source_matrix,
        .probe_entry = train_conditional_target_matrix,
        .probe_target = train_conditional_target_matrix,
        .probe_bytes = PROBE_BODY_BYTES,
        .probe_desc = "probe the training conditional target rather than the victim's architectural path",
    },
    {
        .kind = TRAIN_RET,
        .key = "ret",
        .title = "RET",
        .note = "Training source is a `ret`; probe the training return-site continuation",
        .entry = train_ret_entry_matrix,
        .source = train_ret_source_matrix,
        .probe_entry = train_ret_probe_entry_matrix,
        .probe_target = train_ret_return_site_matrix,
        .probe_bytes = PROBE_BODY_BYTES + RET_PROBE_EXTRA_BYTES,
        .probe_desc = "probe the training return-site continuation from the call/return pair",
    },
};

static const struct victim_meta g_victim_meta[] = {
    {
        .kind = VICTIM_NONBRANCH,
        .key = "nonbranch",
        .title = "Non-branch",
        .note = "Victim source is a non-branch at line offset 60; its fall-through is also its architectural path",
        .entry = victim_nonbranch_source_matrix,
        .entry_addr = victim_nonbranch_source_matrix,
        .source = victim_nonbranch_source_matrix,
        .arch_target = NULL,
        .arch_target_note = "architectural path is straight-line fall-through",
        .fallthrough_probe = victim_nonbranch_fallthrough_matrix,
        .fallthrough_target = victim_nonbranch_fallthrough_matrix,
    },
    {
        .kind = VICTIM_DIRECT,
        .key = "direct",
        .title = "Direct JAL",
        .note = "Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken",
        .entry = victim_direct_source_matrix,
        .entry_addr = victim_direct_source_matrix,
        .source = victim_direct_source_matrix,
        .arch_target = victim_direct_target_matrix,
        .arch_target_note = NULL,
        .fallthrough_probe = victim_direct_fallthrough_matrix,
        .fallthrough_target = victim_direct_fallthrough_matrix,
    },
    {
        .kind = VICTIM_INDIRECT,
        .key = "indirect",
        .title = "Indirect JALR",
        .note = "Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0`",
        .entry = victim_indirect_entry_matrix,
        .entry_addr = victim_indirect_entry_matrix,
        .source = victim_indirect_source_matrix,
        .arch_target = victim_indirect_target_matrix,
        .arch_target_note = NULL,
        .fallthrough_probe = victim_indirect_fallthrough_matrix,
        .fallthrough_target = victim_indirect_fallthrough_matrix,
    },
    {
        .kind = VICTIM_CONDITIONAL,
        .key = "conditional",
        .title = "Conditional BEQ",
        .note = "Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead",
        .entry = victim_conditional_source_matrix,
        .entry_addr = victim_conditional_source_matrix,
        .source = victim_conditional_source_matrix,
        .arch_target = victim_conditional_target_matrix,
        .arch_target_note = NULL,
        .fallthrough_probe = victim_conditional_fallthrough_matrix,
        .fallthrough_target = victim_conditional_fallthrough_matrix,
    },
    {
        .kind = VICTIM_RET,
        .key = "ret",
        .title = "RET",
        .note = "Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through",
        .entry = victim_ret_source_matrix,
        .entry_addr = victim_ret_source_matrix,
        .source = victim_ret_source_matrix,
        .arch_target = NULL,
        .arch_target_note = "architectural target is the caller return address in x1",
        .fallthrough_probe = victim_ret_fallthrough_matrix,
        .fallthrough_target = victim_ret_fallthrough_matrix,
    },
};

static const struct train_meta *find_train(const char *key)
{
    for (size_t i = 0; i < sizeof(g_train_meta) / sizeof(g_train_meta[0]); i++) {
        if (strcmp(g_train_meta[i].key, key) == 0)
            return &g_train_meta[i];
    }
    return NULL;
}

static const struct victim_meta *find_victim(const char *key)
{
    for (size_t i = 0; i < sizeof(g_victim_meta) / sizeof(g_victim_meta[0]); i++) {
        if (strcmp(g_victim_meta[i].key, key) == 0)
            return &g_victim_meta[i];
    }
    return NULL;
}

static void print_case_list(void)
{
    for (size_t ti = 0; ti < sizeof(g_train_meta) / sizeof(g_train_meta[0]); ti++) {
        for (size_t vi = 0; vi < sizeof(g_victim_meta) / sizeof(g_victim_meta[0]); vi++) {
            printf("train_%s__victim_%s\n", g_train_meta[ti].key, g_victim_meta[vi].key);
        }
    }
}

static void build_desc(const struct train_meta *tm,
                       const struct victim_meta *vm,
                       case_desc_t *out,
                       char *name_buf,
                       size_t name_buf_sz,
                       char *title_buf,
                       size_t title_buf_sz,
                       char *probe_buf,
                       size_t probe_buf_sz)
{
    memset(out, 0, sizeof(*out));
    snprintf(name_buf, name_buf_sz, "train_%s__victim_%s", tm->key, vm->key);
    snprintf(title_buf, title_buf_sz, "%s Train -> %s Victim", tm->title, vm->title);

    out->name = name_buf;
    out->title = title_buf;
    out->train_note = tm->note;
    out->victim_note = vm->note;
    out->train_entry = tm->entry;
    out->train_source = tm->source;
    out->victim_entry = vm->entry;
    out->victim_entry_addr = vm->entry_addr;
    out->victim_source = vm->source;
    out->victim_arch_target = vm->arch_target;
    out->victim_arch_target_note = vm->arch_target_note;

    if (tm->kind == TRAIN_NONBRANCH) {
        snprintf(probe_buf, probe_buf_sz,
                 "With non-branch training, %s", tm->probe_desc);
        out->probe_entry = vm->fallthrough_probe;
        out->probe_target = vm->fallthrough_target;
        out->probe_bytes = PROBE_BODY_BYTES;
    } else {
        snprintf(probe_buf, probe_buf_sz,
                 "With %s training, %s", tm->key, tm->probe_desc);
        out->probe_entry = tm->probe_entry;
        out->probe_target = tm->probe_target;
        out->probe_bytes = tm->probe_bytes;
    }
    out->probe_note = probe_buf;
}

static int case_from_name(const char *full_name,
                          const struct train_meta **tm,
                          const struct victim_meta **vm)
{
    const char *mid;
    char train_key[32];
    char victim_key[32];
    size_t train_len;

    if (!full_name || strncmp(full_name, "train_", 6) != 0)
        return -1;
    mid = strstr(full_name + 6, "__victim_");
    if (!mid)
        return -1;

    train_len = (size_t)(mid - (full_name + 6));
    if (train_len == 0 || train_len >= sizeof(train_key))
        return -1;
    memcpy(train_key, full_name + 6, train_len);
    train_key[train_len] = '\0';

    snprintf(victim_key, sizeof(victim_key), "%s", mid + 9);
    *tm = find_train(train_key);
    *vm = find_victim(victim_key);
    if (!*tm || !*vm)
        return -1;
    return 0;
}

int main(int argc, char **argv)
{
    const struct train_meta *tm = NULL;
    const struct victim_meta *vm = NULL;
    case_desc_t desc;
    char name_buf[128];
    char title_buf[128];
    char probe_buf[192];
    char *pass_argv[64];
    int pass_argc = 1;

    if (argc > 1 && strcmp(argv[1], "--list") == 0) {
        print_case_list();
        return 0;
    }

    pass_argv[0] = argv[0];
    // TODO：这里传入的case参数代表什么意思
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--case") == 0 && (i + 1) < argc) {
            if (case_from_name(argv[i + 1], &tm, &vm) != 0) {
                fprintf(stderr, "unknown case '%s'\n", argv[i + 1]);
                return 1;
            }
            i++;
            continue;
        }
        if (pass_argc < (int)(sizeof(pass_argv) / sizeof(pass_argv[0])) - 1)
            pass_argv[pass_argc++] = argv[i];
    }
    pass_argv[pass_argc] = NULL;

    if (!tm || !vm) {
        fprintf(stderr, "usage: %s --case <train_X__victim_Y> [--csv] [--timer auto|rdtime|...] [samples warmup train_reps scenario_reps]\n",
                argv[0]);
        fprintf(stderr, "try: %s --list\n", argv[0]);
        return 1;
    }

    build_desc(tm, vm, &desc,
               name_buf, sizeof(name_buf),
               title_buf, sizeof(title_buf),
               probe_buf, sizeof(probe_buf));
    /*
     * The matrix is implemented by combining one train_meta entry with one
     * victim_meta entry at runtime. The dedicated "non-branch train -> single
     * victim" binaries were early prototypes; the matrix now covers those cases
     * as well, so the legacy single-case sources are archived and no longer built
     * by default.
     */
    return nonbranch_train_if_run(&desc, pass_argc, pass_argv);
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
