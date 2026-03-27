#ifndef C910_SECURITY_LAB_NONBRANCH_TRAIN_IF_RUNTIME_H
#define C910_SECURITY_LAB_NONBRANCH_TRAIN_IF_RUNTIME_H

#include <stddef.h>
#include <stdint.h>

typedef uint64_t (*if_trace_fn_t)(uint64_t);

struct nonbranch_train_if_case {
    const char *name;
    const char *title;
    const char *train_note;
    const char *victim_note;
    const char *probe_note;
    if_trace_fn_t train_entry;
    if_trace_fn_t victim_entry;
    if_trace_fn_t probe_entry;
    const void *train_source;
    const void *victim_entry_addr;
    const void *victim_source;
    const void *victim_arch_target;
    const void *probe_target;
    const char *victim_arch_target_note;
    size_t probe_bytes;
};

int nonbranch_train_if_run(const struct nonbranch_train_if_case *desc,
                           int argc,
                           char **argv);

#endif
