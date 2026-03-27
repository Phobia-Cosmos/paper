#ifndef C910_SECURITY_LAB_NB_STAGE_COMMON_H
#define C910_SECURITY_LAB_NB_STAGE_COMMON_H

#include "timer_backend.h"

#include <stddef.h>
#include <stdint.h>

typedef uint64_t (*nb_stage_fn_t)(uint64_t);

enum nb_victim_kind {
    NB_VICTIM_DIRECT = 0,
    NB_VICTIM_INDIRECT,
    NB_VICTIM_CONDITIONAL,
    NB_VICTIM_RET,
    NB_VICTIM_COUNT,
};

struct nb_perf_counter {
    const char *name;
    uint64_t raw_config;
    int fd;
    int available;
};

const char *nb_victim_kind_name(enum nb_victim_kind kind);
enum timer_backend nb_parse_timer_choice(const char *name, int *ok);
int nb_timer_init_choice(struct timer_ctx *timer, enum timer_backend choice);

void nb_pin_cpu0_realtime(void);
void nb_full_fence(void);

int nb_open_cache_ops(void);
void nb_close_cache_ops(int cache_fd);
int nb_icache_iall(int cache_fd);
int nb_dcache_flush_line(int cache_fd, void *addr);

uint64_t nb_time_call(const struct timer_ctx *timer, nb_stage_fn_t fn, uint64_t x);
uint64_t nb_time_reload_u8(const struct timer_ctx *timer, const volatile uint8_t *p);

int nb_perf_counter_open(struct nb_perf_counter *ctr, uint64_t raw_config, const char *name);
void nb_perf_counter_close(struct nb_perf_counter *ctr);
void nb_perf_counter_reset_enable(struct nb_perf_counter *ctr);
uint64_t nb_perf_counter_disable_read(struct nb_perf_counter *ctr);

void nb_print_addr_short(const char *name, const void *addr);
void nb_print_addr_btb(const char *name, const void *addr);

#endif
