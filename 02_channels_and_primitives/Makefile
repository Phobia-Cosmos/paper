CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -std=gnu11
LDFLAGS ?=

ROOT := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
SRC_DIR := $(ROOT)/src
INC_DIR := $(ROOT)/include
BIN_DIR := $(ROOT)/bin
SCRIPT_DIR := $(ROOT)/scripts
TARGET_MACHINE := $(shell $(CC) -dumpmachine 2>/dev/null)

COMMON_SRC := $(SRC_DIR)/timer_backend.c
GEN_BTB_S := $(SRC_DIR)/generated_btb_stubs.S

PROGS := \
	$(BIN_DIR)/exp_probe_capabilities \
	$(BIN_DIR)/exp_icache_frontend \
	$(BIN_DIR)/exp_icache_evset \
	$(BIN_DIR)/exp_icache_evset_pure \
	$(BIN_DIR)/exp_icache_target_states_pp \
	$(BIN_DIR)/exp_icache_target_states_pp_singleline_min \
	$(BIN_DIR)/exp_dcache_evset \
	$(BIN_DIR)/exp_l2_prime_probe_thp \
	$(BIN_DIR)/exp_l2_prime_probe_hugetlb \
	$(BIN_DIR)/exp_train_probe_transient_v1

all: $(PROGS)

$(BIN_DIR):
	mkdir -p $@

$(BIN_DIR)/exp_probe_capabilities: $(SRC_DIR)/exp_probe_capabilities.c $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_icache_frontend: $(SRC_DIR)/exp_icache_frontend.c $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_icache_evset: $(SRC_DIR)/exp_icache_evset.c $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_icache_evset_pure: $(SRC_DIR)/exp_icache_evset_pure.c $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_icache_target_states_pp: $(SRC_DIR)/exp_icache_target_states_pp.c $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_icache_target_states_pp_singleline_min: $(SRC_DIR)/exp_icache_target_states_pp_singleline_min.c $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_dcache_evset: $(SRC_DIR)/exp_dcache_evset.c $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_l2_prime_probe_thp: $(SRC_DIR)/exp_l2_prime_probe.c $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) -DL2PP_ALLOC_THP $^ -o $@ $(LDFLAGS) -pthread

$(BIN_DIR)/exp_l2_prime_probe_hugetlb: $(SRC_DIR)/exp_l2_prime_probe.c $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) -DL2PP_ALLOC_HUGETLB $^ -o $@ $(LDFLAGS) -pthread

$(GEN_BTB_S): $(SCRIPT_DIR)/gen_btb_stubs.py
	python3 $< --count 1536 --align 64 --out $@

$(BIN_DIR)/exp_train_probe_transient_v1: $(SRC_DIR)/exp_train_probe_transient_v1.c $(COMMON_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(INC_DIR) $^ -o $@ $(LDFLAGS) -lm

clean:
	rm -rf $(BIN_DIR) $(GEN_BTB_S)

.PHONY: all clean
