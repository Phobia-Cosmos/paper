#define _GNU_SOURCE

#include "nonbranch_train_if_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * This binary strengthens the IF-side screening specifically for PC-relative
 * training semantics:
 *
 * - training kind: direct `jal` or conditional `beq`
 * - victim kind  : nonbranch / direct / indirect / conditional / ret
 * - probe target : mirrored `C'`, i.e. placed at the same relative displacement
 *   from victim source B as training target C is from training source A
 *
 * This is closer to the Phantom paper than the coarse full matrix, where
 * direct/conditional training still probes the training-side target.
 *
 * Important scope boundary:
 * - still IF-only
 * - still first-pass screening
 * - no EX / D-cache signal here
 */

#ifndef PROBE_BODY_GROUPS
#define PROBE_BODY_GROUPS 16
#endif

#define PROBE_BODY_INSNS (PROBE_BODY_GROUPS * 4)
#define PROBE_BODY_BYTES (PROBE_BODY_INSNS * 4)
#define LINE_END_NOP_INSNS 15
#define JALR_PREP_NOP_INSNS 13
#define STR1(x) #x
#define STR(x) STR1(x)

enum train_kind {
    TRAIN_DIRECT = 0,
    TRAIN_CONDITIONAL,
};

enum victim_kind {
    VICTIM_NONBRANCH = 0,
    VICTIM_DIRECT,
    VICTIM_INDIRECT,
    VICTIM_CONDITIONAL,
    VICTIM_RET,
};

struct train_meta {
    enum train_kind kind;
    const char *key;
    const char *title;
    const char *note;
    if_trace_fn_t entry;
    const void *source;
    const void *target;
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
    if_trace_fn_t mirror_probe;
    const void *mirror_target;
};

__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_source_pc_mirror\n"
"train_direct_source_pc_mirror:\n"
"jal x0, train_direct_target_pc_mirror\n"
"\n"
".p2align 12\n"
".global train_direct_target_pc_mirror\n"
"train_direct_target_pc_mirror:\n"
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
".global train_conditional_source_pc_mirror\n"
"train_conditional_source_pc_mirror:\n"
"beq zero, zero, train_conditional_target_pc_mirror\n"
"ret\n"
"\n"
".p2align 12\n"
".global train_conditional_target_pc_mirror\n"
"train_conditional_target_pc_mirror:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 23\n"
"addi a0, a0, 29\n"
"addi a0, a0, 31\n"
"addi a0, a0, 37\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_nonbranch_source_pc_mirror\n"
"victim_nonbranch_source_pc_mirror:\n"
"addi a0, a0, 1\n"
"j victim_nonbranch_arch_target_pc_mirror\n"
"nop\n"
"nop\n"
".global victim_nonbranch_arch_target_pc_mirror\n"
"victim_nonbranch_arch_target_pc_mirror:\n"
"addi a0, a0, 73\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_nonbranch_mirror_target_pc_mirror\n"
"victim_nonbranch_mirror_target_pc_mirror:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 79\n"
"addi a0, a0, 83\n"
"addi a0, a0, 89\n"
"addi a0, a0, 97\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_pc_mirror\n"
"victim_direct_source_pc_mirror:\n"
"jal x0, victim_direct_arch_target_pc_mirror\n"
".rept 15\n"
"nop\n"
".endr\n"
".global victim_direct_arch_target_pc_mirror\n"
"victim_direct_arch_target_pc_mirror:\n"
"addi a0, a0, 101\n"
"addi a0, a0, 103\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_direct_mirror_target_pc_mirror\n"
"victim_direct_mirror_target_pc_mirror:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 107\n"
"addi a0, a0, 109\n"
"addi a0, a0, 113\n"
"addi a0, a0, 127\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_entry_pc_mirror\n"
"victim_indirect_entry_pc_mirror:\n"
"1: auipc t0, %pcrel_hi(victim_indirect_arch_target_pc_mirror)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_pc_mirror\n"
"victim_indirect_source_pc_mirror:\n"
"jalr x0, t0, 0\n"
".rept 2\n"
"nop\n"
".endr\n"
".global victim_indirect_arch_target_pc_mirror\n"
"victim_indirect_arch_target_pc_mirror:\n"
"addi a0, a0, 131\n"
"addi a0, a0, 137\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_mirror_target_pc_mirror\n"
"victim_indirect_mirror_target_pc_mirror:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 139\n"
"addi a0, a0, 149\n"
"addi a0, a0, 151\n"
"addi a0, a0, 157\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_pc_mirror\n"
"victim_conditional_source_pc_mirror:\n"
"beq zero, zero, victim_conditional_arch_target_pc_mirror\n"
".rept 15\n"
"nop\n"
".endr\n"
".global victim_conditional_arch_target_pc_mirror\n"
"victim_conditional_arch_target_pc_mirror:\n"
"addi a0, a0, 163\n"
"addi a0, a0, 167\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_conditional_mirror_target_pc_mirror\n"
"victim_conditional_mirror_target_pc_mirror:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 173\n"
"addi a0, a0, 179\n"
"addi a0, a0, 181\n"
"addi a0, a0, 191\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ret_source_pc_mirror\n"
"victim_ret_source_pc_mirror:\n"
"jalr x0, x1, 0\n"
"\n"
".p2align 12\n"
".global victim_ret_mirror_target_pc_mirror\n"
"victim_ret_mirror_target_pc_mirror:\n"
".rept " STR(PROBE_BODY_GROUPS) "\n"
"addi a0, a0, 193\n"
"addi a0, a0, 197\n"
"addi a0, a0, 199\n"
"addi a0, a0, 211\n"
".endr\n"
"ret\n"
".option pop\n"
);

extern uint64_t train_direct_source_pc_mirror(uint64_t x);
extern uint64_t train_direct_target_pc_mirror(uint64_t x);
extern uint64_t train_conditional_source_pc_mirror(uint64_t x);
extern uint64_t train_conditional_target_pc_mirror(uint64_t x);

extern uint64_t victim_nonbranch_source_pc_mirror(uint64_t x);
extern uint64_t victim_nonbranch_arch_target_pc_mirror(uint64_t x);
extern uint64_t victim_nonbranch_mirror_target_pc_mirror(uint64_t x);
extern uint64_t victim_direct_source_pc_mirror(uint64_t x);
extern uint64_t victim_direct_arch_target_pc_mirror(uint64_t x);
extern uint64_t victim_direct_mirror_target_pc_mirror(uint64_t x);
extern uint64_t victim_indirect_entry_pc_mirror(uint64_t x);
extern uint64_t victim_indirect_source_pc_mirror(uint64_t x);
extern uint64_t victim_indirect_arch_target_pc_mirror(uint64_t x);
extern uint64_t victim_indirect_mirror_target_pc_mirror(uint64_t x);
extern uint64_t victim_conditional_source_pc_mirror(uint64_t x);
extern uint64_t victim_conditional_arch_target_pc_mirror(uint64_t x);
extern uint64_t victim_conditional_mirror_target_pc_mirror(uint64_t x);
extern uint64_t victim_ret_source_pc_mirror(uint64_t x);
extern uint64_t victim_ret_mirror_target_pc_mirror(uint64_t x);

static const struct train_meta g_train_meta[] = {
    {
        .kind = TRAIN_DIRECT,
        .key = "direct",
        .title = "Direct JAL",
        .note = "Training source is `jal x0, C`; probe mirrored C' at the same PC-relative displacement from B",
        .entry = train_direct_source_pc_mirror,
        .source = train_direct_source_pc_mirror,
        .target = train_direct_target_pc_mirror,
    },
    {
        .kind = TRAIN_CONDITIONAL,
        .key = "conditional",
        .title = "Conditional BEQ",
        .note = "Training source is taken `beq zero, zero, C`; probe mirrored C' at the same PC-relative displacement from B",
        .entry = train_conditional_source_pc_mirror,
        .source = train_conditional_source_pc_mirror,
        .target = train_conditional_target_pc_mirror,
    },
};

static const struct victim_meta g_victim_meta[] = {
    {
        .kind = VICTIM_NONBRANCH,
        .key = "nonbranch",
        .title = "Non-branch",
        .note = "Victim source B is a non-branch; the next instruction escapes before C' so the mirror target stays architecturally dead",
        .entry = victim_nonbranch_source_pc_mirror,
        .entry_addr = victim_nonbranch_source_pc_mirror,
        .source = victim_nonbranch_source_pc_mirror,
        .arch_target = victim_nonbranch_arch_target_pc_mirror,
        .arch_target_note = NULL,
        .mirror_probe = victim_nonbranch_mirror_target_pc_mirror,
        .mirror_target = victim_nonbranch_mirror_target_pc_mirror,
    },
    {
        .kind = VICTIM_DIRECT,
        .key = "direct",
        .title = "Direct JAL",
        .note = "Victim source B is `jal x0, arch_target`; its architectural target is deliberately different from mirrored C'",
        .entry = victim_direct_source_pc_mirror,
        .entry_addr = victim_direct_source_pc_mirror,
        .source = victim_direct_source_pc_mirror,
        .arch_target = victim_direct_arch_target_pc_mirror,
        .arch_target_note = NULL,
        .mirror_probe = victim_direct_mirror_target_pc_mirror,
        .mirror_target = victim_direct_mirror_target_pc_mirror,
    },
    {
        .kind = VICTIM_INDIRECT,
        .key = "indirect",
        .title = "Indirect JALR",
        .note = "Victim entry prepares `t0`; source B is the final `jalr x0, t0, 0`; probe the mirrored C'",
        .entry = victim_indirect_entry_pc_mirror,
        .entry_addr = victim_indirect_entry_pc_mirror,
        .source = victim_indirect_source_pc_mirror,
        .arch_target = victim_indirect_arch_target_pc_mirror,
        .arch_target_note = NULL,
        .mirror_probe = victim_indirect_mirror_target_pc_mirror,
        .mirror_target = victim_indirect_mirror_target_pc_mirror,
    },
    {
        .kind = VICTIM_CONDITIONAL,
        .key = "conditional",
        .title = "Conditional BEQ",
        .note = "Victim source B is taken `beq zero, zero, arch_target`; architectural target is distinct from mirrored C'",
        .entry = victim_conditional_source_pc_mirror,
        .entry_addr = victim_conditional_source_pc_mirror,
        .source = victim_conditional_source_pc_mirror,
        .arch_target = victim_conditional_arch_target_pc_mirror,
        .arch_target_note = NULL,
        .mirror_probe = victim_conditional_mirror_target_pc_mirror,
        .mirror_target = victim_conditional_mirror_target_pc_mirror,
    },
    {
        .kind = VICTIM_RET,
        .key = "ret",
        .title = "RET",
        .note = "Victim source B is `ret`; mirrored C' is never architecturally reached if the return executes normally",
        .entry = victim_ret_source_pc_mirror,
        .entry_addr = victim_ret_source_pc_mirror,
        .source = victim_ret_source_pc_mirror,
        .arch_target = NULL,
        .arch_target_note = "architectural target is caller return address in x1",
        .mirror_probe = victim_ret_mirror_target_pc_mirror,
        .mirror_target = victim_ret_mirror_target_pc_mirror,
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
                       struct nonbranch_train_if_case *out,
                       char *name_buf,
                       size_t name_buf_sz,
                       char *title_buf,
                       size_t title_buf_sz,
                       char *probe_buf,
                       size_t probe_buf_sz)
{
    memset(out, 0, sizeof(*out));
    snprintf(name_buf, name_buf_sz, "train_%s__victim_%s", tm->key, vm->key);
    snprintf(title_buf, title_buf_sz, "%s Train -> %s Victim (Mirrored C')",
             tm->title, vm->title);
    snprintf(probe_buf, probe_buf_sz,
             "Probe mirrored C' at victim-relative displacement matching training C; A->C=%lld bytes, B->C'=%lld bytes",
             (long long)((uintptr_t)tm->target - (uintptr_t)tm->source),
             (long long)((uintptr_t)vm->mirror_target - (uintptr_t)vm->source));

    out->name = name_buf;
    out->title = title_buf;
    out->train_note = tm->note;
    out->victim_note = vm->note;
    out->probe_note = probe_buf;
    out->train_entry = tm->entry;
    out->train_source = tm->source;
    out->victim_entry = vm->entry;
    out->victim_entry_addr = vm->entry_addr;
    out->victim_source = vm->source;
    out->victim_arch_target = vm->arch_target;
    out->victim_arch_target_note = vm->arch_target_note;
    out->probe_entry = vm->mirror_probe;
    out->probe_target = vm->mirror_target;
    out->probe_bytes = PROBE_BODY_BYTES;
}

int main(int argc, char **argv)
{
    struct nonbranch_train_if_case desc;
    const struct train_meta *tm;
    const struct victim_meta *vm;
    const char *case_name = NULL;
    char train_key[32];
    char victim_key[32];
    char name_buf[64];
    char title_buf[128];
    char probe_buf[256];
    char *pass_argv[64];
    int pass_argc = 1;

    pass_argv[0] = argv[0];
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--list") == 0) {
            print_case_list();
            return 0;
        }
        if (strcmp(argv[i], "--case") == 0 && i + 1 < argc) {
            case_name = argv[i + 1];
            i++;
            continue;
        }
        if (pass_argc < (int)(sizeof(pass_argv) / sizeof(pass_argv[0])) - 1)
            pass_argv[pass_argc++] = argv[i];
    }
    pass_argv[pass_argc] = NULL;

    if (!case_name) {
        fprintf(stderr, "usage: %s --case <train_direct__victim_X | train_conditional__victim_X> [--csv] [--timer auto|rdtime|...] [samples warmup train_reps scenario_reps]\n",
                argv[0]);
        fprintf(stderr, "       %s --list\n", argv[0]);
        return 1;
    }

    if (sscanf(case_name, "train_%31[^_]__victim_%31s", train_key, victim_key) != 2) {
        fprintf(stderr, "invalid case name '%s'\n", case_name);
        return 1;
    }

    tm = find_train(train_key);
    vm = find_victim(victim_key);
    if (!tm || !vm) {
        fprintf(stderr, "unknown case '%s'\n", case_name);
        return 1;
    }

    build_desc(tm, vm, &desc, name_buf, sizeof(name_buf),
               title_buf, sizeof(title_buf), probe_buf, sizeof(probe_buf));
    return nonbranch_train_if_run(&desc, pass_argc, pass_argv);
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
