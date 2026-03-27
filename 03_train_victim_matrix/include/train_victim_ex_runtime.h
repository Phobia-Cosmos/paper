#ifndef C910_SECURITY_LAB_TRAIN_VICTIM_EX_RUNTIME_H
#define C910_SECURITY_LAB_TRAIN_VICTIM_EX_RUNTIME_H

#include <stddef.h>
#include <stdint.h>

typedef uint64_t (*tv_ex_fn_t)(uint64_t);

struct train_victim_ex_case {
    const char *name;
    const char *title;
    const char *train_note;
    const char *victim_note;
    const char *probe_note;
    tv_ex_fn_t train_entry;
    tv_ex_fn_t victim_entry;
    tv_ex_fn_t probe_entry;
    const void *train_source;
    const void *victim_entry_addr;
    const void *victim_source;
    const void *victim_arch_target;
    const void *probe_target;
    const char *victim_arch_target_note;
    size_t probe_code_bytes;
    volatile uint8_t **probe_line_slot;
};

int train_victim_ex_run(const struct train_victim_ex_case *desc,
                        int argc,
                        char **argv);

#endif
