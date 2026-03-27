# C910 Performance-Related Registers (Summary)

This document summarizes the key performance-related CSRs seen in the C910
boot logs and how they affect `rdcycle`/`rdinstret`.

## Core RISC-V Counters

### MCOUNTEREN (CSR 0x306)
- **Role**: Allows lower privilege levels (S/U) to read counters.
- **Effect**: If bit0/1/2 are 1, S/U can read cycle/time/instret.
- **Observed**: `0xffffffff` → access allowed.

### MCOUNTINHIBIT (CSR 0x320)
- **Role**: Stops counters when bits are 1.
- **Effect**: If bit0/1/2 are 1, cycle/time/instret do **not** increment.
- **Observed**: `0xfffffff8` → bits0-2 are 0, so these counters *should* increment.

### SCOUNTEREN (CSR 0x106)
- **Role**: Allows U-mode to read counters.
- **Effect**: If bit0/1/2 are 1, U-mode can read cycle/time/instret.

## T-Head C9xx PMU Control (Vendor CSRs)

### MHPMCR (CSR 0x7f0)
- **Role**: PMU global control (C9xx-specific).
- **Effect**: If 0, counters remain disabled even when MCOUNTINHIBIT allows them.
- **Observed**: `0x0` → counters effectively off.

### SHPMINHIBIT (CSR 0x5c8)
- **Role**: S-mode inhibit for PMU counters.
- **Effect**: Similar to MCOUNTINHIBIT but for S-level PMU counters.

### SHPMCR (CSR 0x5c9)
- **Role**: S-mode PMU control (C9xx-specific).
- **Effect**: Enables PMU counters for S-mode if set.

### MCOUNTERWEN (CSR 0x7c9)
- **Role**: Allows writes/overflow status updates for counters.
- **Observed**: `0x5` (bits for counter0/2 set).

### MHPMER / MHPMSR, SHPMER / SHPMSR
- **Role**: Event selection / status for PMU counters.
- **Effect**: Must be configured for event-based counters; not always needed for
  fixed counters (cycle/instret), but leaving them zero can still disable PMU
  on some platforms.

## C910 Performance Tuning Registers (from doc)

These are **M-mode** registers, not executable in user mode:
- **MHCR** (0x7c1): micro-architecture control register.
- **MHINT** (0x7c5): performance hints for front-end/back-end.
- **MCCR2** (0x7c3): cache/memory timing (RAM delay settings).
- **MXSTATUS** (0x7c0): status/feature enables (T-Head extensions).
- **MSMPR** (0x7f3): system memory protection register.

They are typically set by firmware (OpenSBI/U-Boot). The example values from
the manual represent an "optimal" configuration, but should be applied only
after verifying board-specific DDR timing and stability.

## Interpretation of current boot log
- `MCOUNTEREN=0xffffffff` and `MCOUNTINHIBIT=0xfffffff8` suggest counters
  *should* increment.
- `MHPMCR=0x0` indicates PMU global control is still off, which explains
  `rdcycle`/`rdinstret` delta = 0.

## Proposed debug fix
- In OpenSBI, explicitly set:
  - `MHPMCR |= 0x7`
  - `SHPMCR |= 0x7`
  - `SHPMINHIBIT &= ~0x7`
- Also apply the same logic on **every hart** (not only cold boot hart),
  because these CSRs are per-hart.
- For C910, additionally force-open vendor PMU event gates:
  - `MHPMER |= ~0UL`
  - `SHPMER |= ~0UL`
  - and keep `MHPMCR/SHPMCR` high bits enabled (e.g. `|= 0x2c03`)
- Follow C910 PMU init flow from manual:
  - program fixed `mhpmevent3..31` mapping (`3->0x1`, `4->0x2`, ...)
  - reset `mcycle/minstret/mhpmcounter3..31`
  - then release `MCY/MIR/MHPM3` inhibit bits in `mcountinhibit`
- If Linux PMU flow later calls SBI counter stop, guard fixed counters
  (`cycle`/`instret`, idx 0/2) from being inhibited again in
  `lib/sbi/sbi_pmu.c::pmu_ctr_stop_hw()`.

Then rebuild and replace `fw_dynamic.bin` on the SD card.
