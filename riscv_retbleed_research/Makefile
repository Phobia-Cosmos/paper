# RISC-V Timing Research Makefile

CC = riscv64-linux-gnu-gcc
CFLAGS = -mabi=lp64d -O2 -Wall
LDFLAGS = -static

TARGET = riscv_timing
SRC = riscv_timing.c

.PHONY: all clean upload test run help

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f $(TARGET) *.o

upload: $(TARGET)
	scp $(TARGET) hotspot-riscv:~/research/

test: $(TARGET)
	scp $(TARGET) hotspot-riscv:~/research/
	ssh hotspot-riscv "cd ~/research && ./riscv_timing -a"

run: $(TARGET)
	./$(TARGET)

help:
	@echo "RISC-V Microarchitectural Timing Research"
	@echo ""
	@echo "Targets:"
	@echo "  make          - Build $(TARGET)"
	@echo "  make clean    - Remove binaries"
	@echo "  make upload   - Upload to RISC-V board"
	@echo "  make test     - Upload and run all tests"
	@echo "  make run      - Run locally (needs QEMU)"
	@echo ""
	@echo "Options:"
	@echo "  ./$(TARGET) -t  Cache timing"
	@echo "  ./$(TARGET) -b  Branch prediction"
	@echo "  ./$(TARGET) -r  RAS behavior"
	@echo "  ./$(TARGET) -m  Memory side channel"
	@echo "  ./$(TARGET) -a  All tests"
