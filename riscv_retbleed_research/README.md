# RISC-V Microarchitectural Timing Research Framework

## Platform
- **Board**: T-Head C910 (RISC-V sv39)
- **Kernel**: Linux 6.6.119-th1520
- **ISA**: rv64imafdc_ziccrse_zicntr_zicsr_zifencei_zihpm_xtheadsstc

## Important Notes

### T-Head C910 Restrictions
- `rdcycle` instruction is **disabled** in user mode
- Must use `time` CSR instead: `csrr time`
- Floating point instructions may have issues in user mode

## Build and Run

```bash
# Compile on RISC-V board
gcc -mabi=lp64d -O2 -Wall -static -o riscv_timing riscv_timing.c

# Run all tests
./riscv_timing -a

# Run individual tests
./riscv_timing -t  # Cache timing
./riscv_timing -b  # Branch prediction
./riscv_timing -r  # RAS behavior
./riscv_timing -m  # Memory side channel
```

## Key Findings

| Test | Result |
|------|--------|
| Cache Timing | L1/L2 difference minimal (~0 ns) |
| Branch Prediction | No significant timing difference |
| RAS Behavior | No depth impact observed |
| Memory Side Channel | Sequential access slower than random |

## Architecture Analysis

See `ARCHITECTURE_ANALYSIS.md` for detailed x86 vs RISC-V comparison.

## Files

- `riscv_timing.c` - Main research framework
- `ARCHITECTURE_ANALYSIS.md` - Architecture analysis
- `RESULTS.md` - Previous results summary
