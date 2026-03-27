# SPDX-License-Identifier: GPL-3.0-only
# RISC-V Makefile for C910 (T-Head Meles board)
#
# 当前仅保留与 cache_ops / 缓存权限 / 缓存结构参考仍直接相关的目标。
# 早期 PMU / RAS / scratch 程序已移到 archive/。

CC      := riscv64-linux-gnu-gcc
CFLAGS  += -O0 -Wall

TARGETS := cache_test test_cache_ops_module test_permission_fixed \
           test_exec_mapping_permission

all: $(TARGETS)

cache_test: cache_test.c cache_ops/cache_ops.h
	$(CC) $(CFLAGS) -o $@ $<

test_cache_ops_module: test_cache_ops_module.c cache_ops/cache_ops.h
	$(CC) $(CFLAGS) -o $@ $<

test_permission_fixed: test_permission_fixed.c
	$(CC) $(CFLAGS) -o $@ $<

test_exec_mapping_permission: test_exec_mapping_permission.c
	$(CC) $(CFLAGS) -o $@ $<

.PHONY: clean module module-clean

clean:
	rm -f $(TARGETS) *.o

module:
	$(MAKE) -C cache_ops

module-clean:
	$(MAKE) -C cache_ops clean
