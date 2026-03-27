CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -std=gnu11
LDFLAGS ?=

ROOT := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
TOP_DIR := $(ROOT)/..
BIN_DIR := $(ROOT)/bin
TARGET_MACHINE := $(shell $(CC) -dumpmachine 2>/dev/null)

COMMON_DIR := $(ROOT)/common
BTB_DIR := $(ROOT)/btb
BHT_DIR := $(ROOT)/bht
IBP_DIR := $(ROOT)/ibp
IFU_DIR := $(ROOT)/ifu
DEMO_DIR := $(ROOT)/demo

COMMON_INC_DIR := $(COMMON_DIR)/include
SHARED_INC_DIR := $(TOP_DIR)/02_channels_and_primitives/include
SHARED_TIMER_SRC := $(TOP_DIR)/02_channels_and_primitives/src/timer_backend.c

BTB_SRC_DIR := $(BTB_DIR)/src
BTB_SCRIPT_DIR := $(BTB_DIR)/scripts
BHT_SRC_DIR := $(BHT_DIR)/src
BHT_SCRIPT_DIR := $(BHT_DIR)/scripts
IBP_SRC_DIR := $(IBP_DIR)/src
IBP_SCRIPT_DIR := $(IBP_DIR)/scripts
IFU_SRC_DIR := $(IFU_DIR)/src
DEMO_SRC_DIR := $(DEMO_DIR)/src

GEN_BTB_S := $(BTB_SRC_DIR)/generated_btb_stubs.S
GEN_BTB_SLOT_S := $(BTB_SRC_DIR)/generated_btb_slot_stubs.S
GEN_IBP_S := $(IBP_SRC_DIR)/generated_ibp_stubs.S
GEN_BHT_S := $(BHT_SRC_DIR)/generated_bht_stubs.S

HOST_PROGS := \
	$(BIN_DIR)/demo_data_array_pkt_bank

PROGS :=
ifneq (,$(findstring riscv,$(TARGET_MACHINE)))
PROGS += \
	$(BIN_DIR)/exp_btb_index_v1 \
	$(BIN_DIR)/exp_btb_replacement_v1 \
	$(BIN_DIR)/exp_btb_evict_validate_v1 \
	$(BIN_DIR)/exp_btb_evict_validate_batch_v1 \
	$(BIN_DIR)/exp_btb_indexbit_discrim_v1 \
	$(BIN_DIR)/exp_btb_conflict_refine_v1 \
	$(BIN_DIR)/exp_btb_kernelshare_ukpb_v1 \
	$(BIN_DIR)/exp_btb_kernelshare_scan_v1 \
	$(BIN_DIR)/exp_btb_kernelshare_mode_v1 \
	$(BIN_DIR)/exp_btb_kernelprobe_direct_v1 \
	$(BIN_DIR)/exp_btb_kernelprobe_mode_v1 \
	$(BIN_DIR)/exp_btb_kernelprobe_inproc_perf_v1 \
	$(BIN_DIR)/exp_btb_kernelprobe_inproc_time_v1 \
	$(BIN_DIR)/exp_btb_kernelprobe_dual_time_v1 \
	$(BIN_DIR)/exp_ibp_history_v1 \
	$(BIN_DIR)/exp_bht_selector_alias_v1 \
	$(BIN_DIR)/exp_bht_predictor_fixedghr_v1 \
	$(BIN_DIR)/exp_bht_selector_perf_v1 \
	$(BIN_DIR)/exp_bht_predictor_perf_v1 \
	$(BIN_DIR)/exp_bht_selector_workload_v1 \
	$(BIN_DIR)/exp_bht_predictor_workload_v1
endif

all: $(HOST_PROGS) $(PROGS)
	@if [ -z "$(PROGS)" ]; then \
		echo "No RISC-V targets built on machine $(TARGET_MACHINE)."; \
		echo "Run make on the TH1520 board to build experiments."; \
	fi

$(BIN_DIR):
	mkdir -p $@

$(GEN_BTB_S): $(BTB_SCRIPT_DIR)/gen_btb_stubs.py
	python3 $< --count 1536 --align 64 --out $@

$(GEN_BTB_SLOT_S): $(BTB_SCRIPT_DIR)/gen_btb_slot_j_stubs.py
	python3 $< --count 1536 --align 64 --branch-offset 16 --prefix btb_slot --out $@

$(GEN_IBP_S): $(IBP_SCRIPT_DIR)/gen_ibp_stubs.py
	python3 $< --targets 512 --sites 256 --align 64 --out $@

$(GEN_BHT_S): $(BHT_SCRIPT_DIR)/gen_bht_stubs.py
	python3 $< --count 1536 --align 64 --offset-cycle 4 --offset-step 8 --out $@

$(BIN_DIR)/exp_btb_index_v1: $(BTB_SRC_DIR)/exp_btb_index_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_btb_replacement_v1: $(BTB_SRC_DIR)/exp_btb_replacement_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_evict_validate_v1: $(BTB_SRC_DIR)/exp_btb_evict_validate_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_evict_validate_batch_v1: $(BTB_SRC_DIR)/exp_btb_evict_validate_batch_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_indexbit_discrim_v1: $(BTB_SRC_DIR)/exp_btb_indexbit_discrim_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_conflict_refine_v1: $(BTB_SRC_DIR)/exp_btb_conflict_refine_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_kernelshare_ukpb_v1: $(BTB_SRC_DIR)/exp_btb_kernelshare_ukpb_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_SLOT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_kernelshare_scan_v1: $(BTB_SRC_DIR)/exp_btb_kernelshare_scan_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_SLOT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_kernelshare_mode_v1: $(BTB_SRC_DIR)/exp_btb_kernelshare_mode_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_SLOT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_kernelprobe_direct_v1: $(BTB_SRC_DIR)/exp_btb_kernelprobe_direct_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_SLOT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_kernelprobe_mode_v1: $(BTB_SRC_DIR)/exp_btb_kernelprobe_mode_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_SLOT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_kernelprobe_inproc_perf_v1: $(BTB_SRC_DIR)/exp_btb_kernelprobe_inproc_perf_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_SLOT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_kernelprobe_inproc_time_v1: $(BTB_SRC_DIR)/exp_btb_kernelprobe_inproc_time_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_SLOT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_btb_kernelprobe_dual_time_v1: $(BTB_SRC_DIR)/exp_btb_kernelprobe_dual_time_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_SLOT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_ibp_history_v1: $(IBP_SRC_DIR)/exp_ibp_history_v1.c $(SHARED_TIMER_SRC) $(GEN_IBP_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_bht_selector_alias_v1: $(BHT_SRC_DIR)/exp_bht_selector_alias_v1.c $(SHARED_TIMER_SRC) $(GEN_BHT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) -I$(BHT_SRC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_bht_predictor_fixedghr_v1: $(BHT_SRC_DIR)/exp_bht_predictor_fixedghr_v1.c $(SHARED_TIMER_SRC) $(GEN_BHT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) -I$(BHT_SRC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_bht_selector_perf_v1: $(BHT_SRC_DIR)/exp_bht_selector_perf_v1.c $(SHARED_TIMER_SRC) $(GEN_BHT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) -I$(BHT_SRC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_bht_predictor_perf_v1: $(BHT_SRC_DIR)/exp_bht_predictor_perf_v1.c $(SHARED_TIMER_SRC) $(GEN_BHT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) -I$(BHT_SRC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_bht_selector_workload_v1: $(BHT_SRC_DIR)/exp_bht_selector_workload_v1.c $(SHARED_TIMER_SRC) $(GEN_BHT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) -I$(BHT_SRC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_bht_predictor_workload_v1: $(BHT_SRC_DIR)/exp_bht_predictor_workload_v1.c $(SHARED_TIMER_SRC) $(GEN_BHT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) -I$(BHT_SRC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/exp_ifu_perf_microbench_v1: $(IFU_SRC_DIR)/exp_ifu_perf_microbench_v1.c $(SHARED_TIMER_SRC) $(GEN_BTB_S) $(GEN_BHT_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -I$(COMMON_INC_DIR) -I$(SHARED_INC_DIR) -I$(BHT_SRC_DIR) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/demo_data_array_pkt_bank: $(DEMO_SRC_DIR)/demo_data_array_pkt_bank.c | $(BIN_DIR)
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

clean:
	rm -rf $(BIN_DIR) $(GEN_BTB_S) $(GEN_BTB_SLOT_S) $(GEN_IBP_S) $(GEN_BHT_S)

.PHONY: all clean
