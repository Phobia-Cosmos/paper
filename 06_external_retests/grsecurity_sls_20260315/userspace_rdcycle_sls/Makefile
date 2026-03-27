CC ?= gcc
CFLAGS ?= -O2 -Wall -Wextra -std=gnu11

BIN := exp_userspace_sls_rdcycle

all: $(BIN)

$(BIN): exp_userspace_sls_rdcycle.c
	$(CC) $(CFLAGS) -o $@ $< -lm

clean:
	rm -f $(BIN)

.PHONY: all clean
