CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -std=gnu11
LDFLAGS ?=

ROOT := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
SRC_DIR := $(ROOT)/src
INC_DIR := $(ROOT)/include
BIN_DIR := $(ROOT)/bin
SCRIPT_DIR := $(ROOT)/scripts
SHARED_SRC_DIR := $(ROOT)/../02_channels_and_primitives/src
SHARED_INC_DIR := $(ROOT)/../02_channels_and_primitives/include
SHARED_SCRIPT_DIR := $(ROOT)/../02_channels_and_primitives/scripts
TARGET_MACHINE := $(shell $(CC) -dumpmachine 2>/dev/null)

COMMON_SRC := $(SHARED_SRC_DIR)/timer_backend.c
GEN_BTB_S := $(SRC_DIR)/generated_btb_stubs.S
NB_IF_COMMON_SRC := $(SRC_DIR)/nonbranch_train_if_runtime.c
EX_COMMON_SRC := $(SRC_DIR)/train_victim_ex_runtime.c
NB_STAGE_COMMON_SRC := $(SRC_DIR)/nb_stage_common.c

PROGS :=
ifneq (,$(findstring riscv,$(TARGET_MACHINE)))
PROGS += $(BIN_DIR)/exp_branch_icache_trace_ab
PROGS += $(BIN_DIR)/exp_full_train_victim_if_matrix
PROGS += $(BIN_DIR)/exp_full_train_victim_ex_matrix
PROGS += $(BIN_DIR)/exp_pc_relative_mirror_if_matrix
PROGS += $(BIN_DIR)/exp_direct_alias_followup_if
PROGS += $(BIN_DIR)/exp_indirect_alias_followup_if
PROGS += $(BIN_DIR)/exp_indirect_alias_followup_ex_fr
PROGS += $(BIN_DIR)/exp_nb_victim_if
PROGS += $(BIN_DIR)/exp_nb_victim_id
PROGS += $(BIN_DIR)/exp_nb_victim_ex
PROGS += $(BIN_DIR)/exp_nb_victim_if_alias
PROGS += $(BIN_DIR)/exp_nb_victim_id_alias
PROGS += $(BIN_DIR)/exp_nb_victim_ex_alias
PROGS += $(BIN_DIR)/exp_indirect_self_if_baseline
PROGS += $(BIN_DIR)/exp_indirect_self_ex_baseline
PROGS += $(BIN_DIR)/exp_bht_self_baseline
PROGS += $(BIN_DIR)/exp_indirect_alias_ex_baseline
endif

all: $(PROGS)
	@if [ -z "$(PROGS)" ]; then \
		echo "No RISC-V targets built on machine $(TARGET_MACHINE)."; \
		echo "Run make with riscv64-linux-gnu-gcc to build the experiment."; \
	fi

$(BIN_DIR):
	mkdir -p $@

$(GEN_BTB_S): $(SHARED_SCRIPT_DIR)/gen_btb_stubs.py | $(BIN_DIR)
	python3 $< --count 1536 --align 64 --out $@

$(BIN_DIR)/exp_branch_icache_trace_ab: $(SRC_DIR)/exp_branch_icache_trace_ab.c $(COMMON_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_full_train_victim_if_matrix: $(SRC_DIR)/exp_full_train_victim_if_matrix.c $(NB_IF_COMMON_SRC) $(COMMON_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_full_train_victim_ex_matrix: $(SRC_DIR)/exp_full_train_victim_ex_matrix.c $(EX_COMMON_SRC) $(COMMON_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_pc_relative_mirror_if_matrix: $(SRC_DIR)/exp_pc_relative_mirror_if_matrix.c $(NB_IF_COMMON_SRC) $(COMMON_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_direct_alias_followup_if: $(SRC_DIR)/exp_direct_alias_followup_if.c $(COMMON_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_indirect_alias_followup_if: $(SRC_DIR)/exp_indirect_alias_followup_if.c $(COMMON_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_indirect_alias_followup_ex_fr: $(SRC_DIR)/exp_indirect_alias_followup_ex_fr.c $(COMMON_SRC) $(GEN_BTB_S) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_nb_victim_if: $(SRC_DIR)/exp_nb_victim_if.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_nb_victim_id: $(SRC_DIR)/exp_nb_victim_id.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_nb_victim_ex: $(SRC_DIR)/exp_nb_victim_ex.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_nb_victim_if_alias: $(SRC_DIR)/exp_nb_victim_if_alias.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_nb_victim_id_alias: $(SRC_DIR)/exp_nb_victim_id_alias.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_nb_victim_ex_alias: $(SRC_DIR)/exp_nb_victim_ex_alias.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_indirect_self_if_baseline: $(SRC_DIR)/exp_indirect_self_if_baseline.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_indirect_self_ex_baseline: $(SRC_DIR)/exp_indirect_self_ex_baseline.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_bht_self_baseline: $(SRC_DIR)/exp_bht_self_baseline.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

$(BIN_DIR)/exp_indirect_alias_ex_baseline: $(SRC_DIR)/exp_indirect_alias_ex_baseline.c $(NB_STAGE_COMMON_SRC) $(COMMON_SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -march=rv64g -mabi=lp64d -fno-pie -no-pie -I$(INC_DIR) -I$(SHARED_INC_DIR) $^ -o $@ $(LDFLAGS) -lm

clean:
	rm -rf $(BIN_DIR) $(GEN_BTB_S)

.PHONY: all clean
