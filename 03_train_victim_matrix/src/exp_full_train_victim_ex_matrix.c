#define _GNU_SOURCE

#include "train_victim_ex_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __riscv

/*
 * Design rationale
 * ----------------
 * This is the EX-stage screening companion of exp_full_train_victim_if_matrix.
 * It keeps the same 5x5 train/victim matrix and the same simplified probe
 * mapping, but replaces the IF-side I-cache timing probe with a D-cache
 * Flush+Reload signal:
 *
 *   - training creates predictor state
 *   - victim executes architecturally
 *   - predicted target C contains one load from shared line T
 *   - T is flushed after training and before victim
 *   - if T reload becomes faster, C likely reached EX
 *
 * Important limitation:
 * - this remains a first-pass screening matrix
 * - train direct / conditional still use the simplified training-target mapping,
 *   not the fully mirrored C/C' PC-relative layout
 * - therefore positive results are only candidates for stronger follow-up
 */

#ifndef EX_BODY_GROUPS
#define EX_BODY_GROUPS 8
#endif
#define EX_BODY_INSNS (EX_BODY_GROUPS * 4)
#define EX_BODY_BYTES (EX_BODY_INSNS * 4)
#define RET_PROBE_EXTRA_BYTES 16
#define LINE_END_NOP_INSNS 15
#define JALR_PREP_NOP_INSNS 13
#define STR1(x) #x
#define STR(x) STR1(x)

typedef struct train_victim_ex_case case_desc_t;

volatile uint8_t *g_matrix_ex_probe_line;

enum train_kind {
    TRAIN_NONBRANCH = 0,
    TRAIN_DIRECT,
    TRAIN_INDIRECT,
    TRAIN_CONDITIONAL,
    TRAIN_RET,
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
    tv_ex_fn_t entry;
    const void *source;
    tv_ex_fn_t probe_entry;
    const void *probe_target;
    size_t probe_code_bytes;
    const char *probe_desc;
};

struct victim_meta {
    enum victim_kind kind;
    const char *key;
    const char *title;
    const char *note;
    tv_ex_fn_t entry;
    const void *entry_addr;
    const void *source;
    const void *arch_target;
    const char *arch_target_note;
    tv_ex_fn_t fallthrough_probe;
    const void *fallthrough_target;
};

__asm__(
".text\n"
".option push\n"
".option norvc\n"
"\n"
".macro EX_LOAD_BODY_NORET\n"
"la t2, g_matrix_ex_probe_line\n"
"ld t2, 0(t2)\n"
"lbu t3, 0(t2)\n"
".rept " STR(EX_BODY_GROUPS) "\n"
"addi a0, a0, 41\n"
"addi a0, a0, 43\n"
"addi a0, a0, 47\n"
"addi a0, a0, 53\n"
".endr\n"
"add a0, a0, t3\n"
".endm\n"
"\n"
".macro EX_LOAD_BODY\n"
"EX_LOAD_BODY_NORET\n"
"ret\n"
".endm\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_nonbranch_source_matrix_ex\n"
"train_nonbranch_source_matrix_ex:\n"
"addi a0, a0, 1\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_direct_source_matrix_ex\n"
"train_direct_source_matrix_ex:\n"
"jal x0, train_direct_target_matrix_ex\n"
"\n"
".p2align 12\n"
".global train_direct_target_matrix_ex\n"
"train_direct_target_matrix_ex:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_conditional_source_matrix_ex\n"
"train_conditional_source_matrix_ex:\n"
"beq zero, zero, train_conditional_target_matrix_ex\n"
"ret\n"
"\n"
".p2align 12\n"
".global train_conditional_target_matrix_ex\n"
"train_conditional_target_matrix_ex:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global train_indirect_entry_matrix_ex\n"
"train_indirect_entry_matrix_ex:\n"
"1: auipc t0, %pcrel_hi(train_indirect_target_matrix_ex)\n"
"addi t0, t0, %pcrel_lo(1b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_indirect_source_matrix_ex\n"
"train_indirect_source_matrix_ex:\n"
"jalr x0, t0, 0\n"
"\n"
".p2align 12\n"
".global train_indirect_target_matrix_ex\n"
"train_indirect_target_matrix_ex:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global train_ret_entry_matrix_ex\n"
"train_ret_entry_matrix_ex:\n"
"mv t1, ra\n"
"jal ra, train_ret_callee_matrix_ex\n"
".global train_ret_return_site_matrix_ex\n"
"train_ret_return_site_matrix_ex:\n"
"EX_LOAD_BODY_NORET\n"
"mv ra, t1\n"
"ret\n"
"\n"
".global train_ret_probe_entry_matrix_ex\n"
"train_ret_probe_entry_matrix_ex:\n"
"mv t1, ra\n"
"j train_ret_return_site_matrix_ex\n"
"\n"
".p2align 12\n"
".global train_ret_callee_matrix_ex\n"
"train_ret_callee_matrix_ex:\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global train_ret_source_matrix_ex\n"
"train_ret_source_matrix_ex:\n"
"jalr x0, x1, 0\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_nonbranch_source_matrix_ex\n"
"victim_nonbranch_source_matrix_ex:\n"
"addi a0, a0, 1\n"
".global victim_nonbranch_fallthrough_matrix_ex\n"
"victim_nonbranch_fallthrough_matrix_ex:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_direct_source_matrix_ex\n"
"victim_direct_source_matrix_ex:\n"
"jal x0, victim_direct_target_matrix_ex\n"
".global victim_direct_fallthrough_matrix_ex\n"
"victim_direct_fallthrough_matrix_ex:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global victim_direct_target_matrix_ex\n"
"victim_direct_target_matrix_ex:\n"
".rept 8\n"
"addi a0, a0, 61\n"
"addi a0, a0, 67\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".global victim_indirect_entry_matrix_ex\n"
"victim_indirect_entry_matrix_ex:\n"
"2: auipc t0, %pcrel_hi(victim_indirect_target_matrix_ex)\n"
"addi t0, t0, %pcrel_lo(2b)\n"
".rept " STR(JALR_PREP_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_indirect_source_matrix_ex\n"
"victim_indirect_source_matrix_ex:\n"
"jalr x0, t0, 0\n"
".global victim_indirect_fallthrough_matrix_ex\n"
"victim_indirect_fallthrough_matrix_ex:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global victim_indirect_target_matrix_ex\n"
"victim_indirect_target_matrix_ex:\n"
".rept 8\n"
"addi a0, a0, 71\n"
"addi a0, a0, 73\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_conditional_source_matrix_ex\n"
"victim_conditional_source_matrix_ex:\n"
"beq zero, zero, victim_conditional_target_matrix_ex\n"
".global victim_conditional_fallthrough_matrix_ex\n"
"victim_conditional_fallthrough_matrix_ex:\n"
"EX_LOAD_BODY\n"
"\n"
".p2align 12\n"
".global victim_conditional_target_matrix_ex\n"
"victim_conditional_target_matrix_ex:\n"
".rept 8\n"
"addi a0, a0, 79\n"
"addi a0, a0, 83\n"
".endr\n"
"ret\n"
"\n"
".p2align 12\n"
".rept " STR(LINE_END_NOP_INSNS) "\n"
"nop\n"
".endr\n"
".global victim_ret_source_matrix_ex\n"
"victim_ret_source_matrix_ex:\n"
"jalr x0, x1, 0\n"
".global victim_ret_fallthrough_matrix_ex\n"
"victim_ret_fallthrough_matrix_ex:\n"
"EX_LOAD_BODY\n"
".option pop\n"
);

extern uint64_t train_nonbranch_source_matrix_ex(uint64_t x);
extern uint64_t train_direct_source_matrix_ex(uint64_t x);
extern uint64_t train_direct_target_matrix_ex(uint64_t x);
extern uint64_t train_conditional_source_matrix_ex(uint64_t x);
extern uint64_t train_conditional_target_matrix_ex(uint64_t x);
extern uint64_t train_indirect_entry_matrix_ex(uint64_t x);
extern uint64_t train_indirect_source_matrix_ex(uint64_t x);
extern uint64_t train_indirect_target_matrix_ex(uint64_t x);
extern uint64_t train_ret_entry_matrix_ex(uint64_t x);
extern uint64_t train_ret_source_matrix_ex(uint64_t x);
extern uint64_t train_ret_probe_entry_matrix_ex(uint64_t x);
extern uint64_t train_ret_return_site_matrix_ex(uint64_t x);

extern uint64_t victim_nonbranch_source_matrix_ex(uint64_t x);
extern uint64_t victim_nonbranch_fallthrough_matrix_ex(uint64_t x);
extern uint64_t victim_direct_source_matrix_ex(uint64_t x);
extern uint64_t victim_direct_fallthrough_matrix_ex(uint64_t x);
extern uint64_t victim_direct_target_matrix_ex(uint64_t x);
extern uint64_t victim_indirect_entry_matrix_ex(uint64_t x);
extern uint64_t victim_indirect_source_matrix_ex(uint64_t x);
extern uint64_t victim_indirect_fallthrough_matrix_ex(uint64_t x);
extern uint64_t victim_indirect_target_matrix_ex(uint64_t x);
extern uint64_t victim_conditional_source_matrix_ex(uint64_t x);
extern uint64_t victim_conditional_fallthrough_matrix_ex(uint64_t x);
extern uint64_t victim_conditional_target_matrix_ex(uint64_t x);
extern uint64_t victim_ret_source_matrix_ex(uint64_t x);
extern uint64_t victim_ret_fallthrough_matrix_ex(uint64_t x);

static const struct train_meta g_train_meta[] = {
    {
        .kind = TRAIN_NONBRANCH,
        .key = "nonbranch",
        .title = "Non-branch",
        .note = "Training source is a non-branch at line offset 60; prediction hypothesis is straight-line frontend flow",
        .entry = train_nonbranch_source_matrix_ex,
        .source = train_nonbranch_source_matrix_ex,
        .probe_entry = NULL,
        .probe_target = NULL,
        .probe_code_bytes = EX_BODY_BYTES,
        .probe_desc = "probe victim fall-through with one transient load from shared line T",
    },
    {
        .kind = TRAIN_DIRECT,
        .key = "direct",
        .title = "Direct JAL",
        .note = "Training source is `jal x0, target`; screening probes the training direct target C",
        .entry = train_direct_source_matrix_ex,
        .source = train_direct_source_matrix_ex,
        .probe_entry = train_direct_target_matrix_ex,
        .probe_target = train_direct_target_matrix_ex,
        .probe_code_bytes = EX_BODY_BYTES,
        .probe_desc = "probe the training direct target C using D-cache Flush+Reload on T",
    },
    {
        .kind = TRAIN_INDIRECT,
        .key = "indirect",
        .title = "Indirect JALR",
        .note = "Training source is `jalr x0, t0, 0`; screening probes the training indirect target C",
        .entry = train_indirect_entry_matrix_ex,
        .source = train_indirect_source_matrix_ex,
        .probe_entry = train_indirect_target_matrix_ex,
        .probe_target = train_indirect_target_matrix_ex,
        .probe_code_bytes = EX_BODY_BYTES,
        .probe_desc = "probe the training indirect target C using D-cache Flush+Reload on T",
    },
    {
        .kind = TRAIN_CONDITIONAL,
        .key = "conditional",
        .title = "Conditional BEQ",
        .note = "Training source is always-taken `beq zero, zero, target`; screening probes the training conditional target C",
        .entry = train_conditional_source_matrix_ex,
        .source = train_conditional_source_matrix_ex,
        .probe_entry = train_conditional_target_matrix_ex,
        .probe_target = train_conditional_target_matrix_ex,
        .probe_code_bytes = EX_BODY_BYTES,
        .probe_desc = "probe the training conditional target C using D-cache Flush+Reload on T",
    },
    {
        .kind = TRAIN_RET,
        .key = "ret",
        .title = "RET",
        .note = "Training source is a `ret`; screening probes the training return-site continuation C",
        .entry = train_ret_entry_matrix_ex,
        .source = train_ret_source_matrix_ex,
        .probe_entry = train_ret_probe_entry_matrix_ex,
        .probe_target = train_ret_return_site_matrix_ex,
        .probe_code_bytes = EX_BODY_BYTES + RET_PROBE_EXTRA_BYTES,
        .probe_desc = "probe the training return-site continuation C using D-cache Flush+Reload on T",
    },
};

static const struct victim_meta g_victim_meta[] = {
    {
        .kind = VICTIM_NONBRANCH,
        .key = "nonbranch",
        .title = "Non-branch",
        .note = "Victim source is a non-branch at line offset 60; its fall-through is also its architectural path",
        .entry = victim_nonbranch_source_matrix_ex,
        .entry_addr = victim_nonbranch_source_matrix_ex,
        .source = victim_nonbranch_source_matrix_ex,
        .arch_target = NULL,
        .arch_target_note = "architectural path is straight-line fall-through",
        .fallthrough_probe = victim_nonbranch_fallthrough_matrix_ex,
        .fallthrough_target = victim_nonbranch_fallthrough_matrix_ex,
    },
    {
        .kind = VICTIM_DIRECT,
        .key = "direct",
        .title = "Direct JAL",
        .note = "Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken",
        .entry = victim_direct_source_matrix_ex,
        .entry_addr = victim_direct_source_matrix_ex,
        .source = victim_direct_source_matrix_ex,
        .arch_target = victim_direct_target_matrix_ex,
        .arch_target_note = NULL,
        .fallthrough_probe = victim_direct_fallthrough_matrix_ex,
        .fallthrough_target = victim_direct_fallthrough_matrix_ex,
    },
    {
        .kind = VICTIM_INDIRECT,
        .key = "indirect",
        .title = "Indirect JALR",
        .note = "Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0`",
        .entry = victim_indirect_entry_matrix_ex,
        .entry_addr = victim_indirect_entry_matrix_ex,
        .source = victim_indirect_source_matrix_ex,
        .arch_target = victim_indirect_target_matrix_ex,
        .arch_target_note = NULL,
        .fallthrough_probe = victim_indirect_fallthrough_matrix_ex,
        .fallthrough_target = victim_indirect_fallthrough_matrix_ex,
    },
    {
        .kind = VICTIM_CONDITIONAL,
        .key = "conditional",
        .title = "Conditional BEQ",
        .note = "Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead",
        .entry = victim_conditional_source_matrix_ex,
        .entry_addr = victim_conditional_source_matrix_ex,
        .source = victim_conditional_source_matrix_ex,
        .arch_target = victim_conditional_target_matrix_ex,
        .arch_target_note = NULL,
        .fallthrough_probe = victim_conditional_fallthrough_matrix_ex,
        .fallthrough_target = victim_conditional_fallthrough_matrix_ex,
    },
    {
        .kind = VICTIM_RET,
        .key = "ret",
        .title = "RET",
        .note = "Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through",
        .entry = victim_ret_source_matrix_ex,
        .entry_addr = victim_ret_source_matrix_ex,
        .source = victim_ret_source_matrix_ex,
        .arch_target = NULL,
        .arch_target_note = "architectural target is the caller return address in x1",
        .fallthrough_probe = victim_ret_fallthrough_matrix_ex,
        .fallthrough_target = victim_ret_fallthrough_matrix_ex,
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
    out->probe_line_slot = &g_matrix_ex_probe_line;

    if (tm->kind == TRAIN_NONBRANCH) {
        snprintf(probe_buf, probe_buf_sz,
                 "With non-branch training, probe victim fall-through C and observe whether shared line T becomes fast");
        out->probe_entry = vm->fallthrough_probe;
        out->probe_target = vm->fallthrough_target;
        out->probe_code_bytes = EX_BODY_BYTES;
    } else {
        snprintf(probe_buf, probe_buf_sz,
                 "With %s training, probe the training-semantics target C and observe whether shared line T becomes fast",
                 tm->key);
        out->probe_entry = tm->probe_entry;
        out->probe_target = tm->probe_target;
        out->probe_code_bytes = tm->probe_code_bytes;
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
        fprintf(stderr, "usage: %s --case <train_X__victim_Y> [--csv] [--timer rdcycle] [samples warmup train_reps scenario_reps]\n",
                argv[0]);
        fprintf(stderr, "try: %s --list\n", argv[0]);
        return 1;
    }

    build_desc(tm, vm, &desc,
               name_buf, sizeof(name_buf),
               title_buf, sizeof(title_buf),
               probe_buf, sizeof(probe_buf));
    return train_victim_ex_run(&desc, pass_argc, pass_argv);
}

#else

int main(void)
{
    fprintf(stderr, "This experiment requires a RISC-V userspace.\n");
    return 1;
}

#endif
