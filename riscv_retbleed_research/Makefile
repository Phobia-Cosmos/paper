# SPDX-License-Identifier: GPL-3.0-only
# RISC-V Research Framework Makefile

CC = riscv64-linux-gnu-gcc
CFLAGS = -O2 -Wall -Wextra
LDFLAGS = -static

TARGET = timing_framework
SRC = timing_framework.c

.PHONY: all clean run upload test

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f $(TARGET) *.o

run: $(TARGET)
	./$(TARGET)

upload: $(TARGET)
	scp $(TARGET) hotspot-riscv:~/research/

test: $(TARGET)
	scp $(TARGET) hotspot-riscv:~/research/
	ssh hotspot-riscv "cd ~/research && timeout 60 ./$(TARGET) -a"

help:
	@echo "RISC-V 微架构研究框架"
	@echo ""
	@echo "目标: $(TARGET)"
	@echo ""
	@echo "编译选项:"
	@echo "  make              - 编译框架"
	@echo "  make clean        - 清理"
	@echo "  make run          - 本地运行 (需要RISC-V QEMU)"
	@echo "  make upload       - 上传到hotspot-riscv"
	@echo "  make test         - 上传并运行所有实验"
	@echo ""
	@echo "实验选项:"
	@echo "  ./$(TARGET) -t    - 基础时序测量"
	@echo "  ./$(TARGET) -b    - 分支预测分析"
	@echo "  ./$(TARGET) -r    - RAS行为分析"
	@echo "  ./$(TARGET) -m    - 内存侧信道分析"
	@echo "  ./$(TARGET) -a    - 运行所有实验"
