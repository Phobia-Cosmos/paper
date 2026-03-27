ROOT := $(CURDIR)
SRC  := $(ROOT)/src/exp_spectre_v1_if_demo.c
BIN  := $(ROOT)/bin/exp_spectre_v1_if_demo
CC   ?= riscv64-linux-gnu-gcc
CFLAGS := -O2 -g -Wall -Wextra -std=gnu11 -march=rv64g -mabi=lp64d -static -fno-pie -no-pie

all: $(BIN)

$(BIN): $(SRC)
	@mkdir -p $(ROOT)/bin
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -rf $(ROOT)/bin
