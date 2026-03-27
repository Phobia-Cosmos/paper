# RDcycle Status (Meles 16GB)

Date: 2026-03-03

## Goal
Enable rdcycle/rdinstret on Milk-V Meles (C910) and keep a reproducible boot chain.

## Current State (Summary)
- Board boots with RevyOS OpenSBI build and prints logs.
- M-mode CSR gates are forced open in OpenSBI (counters enabled), including
  per-hart force and fixed-counter keepcycle guard.
- User-space rdcycle/rdinstret still report delta=0.
- Kernel module rdcycle test also reports delta=0.

## Key Logs (Latest)
- Boot banner reports: OpenSBI v1.3-492-g1b8e883a
- HSM device: light-ppu
- Counters (after force):
  - MCOUNTINHIBIT = 0x0
  - MCOUNTEREN = 0xffffffff
  - SCOUNTEREN = 0xffffffff
  - MCOUNTERWEN = 0xfffffffd
  - MHPMCR/SHPMCR = 0x2c03

## OpenSBI Variants Built
- Upstream v1.6 (generic/thead): HSM missing; random boot hart.
- thead-opensbi (T-Head fork): HSM + CSR logs + boot-hart-id fix; linux SMP issue persisted.
- revyos-opensbi (this run): forced CSR open + logs.

## Artifacts (flash_images)
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.orig-20251225
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.thead-opensbi-log
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.thead-opensbi-log-hsm
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.thead-opensbi-log-hsm-csr
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.thead-opensbi-log-hsm-csr-fdt
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-log
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-keepcycle-mmodefull
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-keepcycle-mmodefull-autopolarity
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-keepcycle-mmodefull-deepprobe
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-keepcycle-mmodefull-deepprobe-perfstate
- /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-mmodefull-fixedmap

## What Was Modified
### revyos-opensbi
- Added CSR log block to:
  - /home/undefined/Desktop/paper/00_board_firmware/revyos-opensbi/lib/sbi/sbi_init.c
- Forced counter enable + before/after print:
  - /home/undefined/Desktop/paper/00_board_firmware/revyos-opensbi/platform/generic/thead/thead-generic.c
- Keep fixed counter0/2 running when PMU stop is called:
  - /home/undefined/Desktop/paper/00_board_firmware/revyos-opensbi/lib/sbi/sbi_pmu.c
- Added M-mode self-check log:
  - `thead: hartX mcycle_delta=... minstret_delta=...`
- Added alternate mcountinhibit polarity probe when delta is still zero:
  - `thead: hartX alt(mcountinh|=0x5) ...`
  - `thead: hartX using alternate mcountinh polarity for CY/IR`
- Added deep probes for remaining M-mode suspects:
  - `scycle_delta`, `shpmcounter3_delta`, `time_delta`
  - `smcntrpmf` presence
  - `mcyclecfg/minstretcfg` before/after clear
- Added core performance-state force (aligned with light-c910 SPL):
  - set/check `smpen`, `mccr2`, `mhcr`, `mxstatus`, `mhint`, `mhint2`, `mhint4`
- Added C910-manual PMU init sequence:
  - program fixed `mhpmevent3..31` mapping
  - reset `mcycle/minstret/mhpmcounter3..31`
  - release `MCY/MIR/MHPM3` inhibit bits after init

### thead-opensbi
- Added CSR log block to:
  - /home/undefined/Desktop/paper/00_board_firmware/thead-opensbi/lib/sbi/sbi_init.c
- Added HSM matching + CSR force + boot-hart-id fix:
  - /home/undefined/Desktop/paper/00_board_firmware/thead-opensbi/platform/generic/light_c910.c

## Tests Run (On Board)
- perf_user_access:
  - sudo sh -c 'echo 2 > /proc/sys/kernel/perf_user_access'
- User-space rdcycle test:
  - /home/debian/02_channels_and_primitives/bin/exp_probe_capabilities
  - Output: rdcycle delta=0, rdinstret delta=0
- Kernel module test:
  - insmod counter_check.ko test_rdcycle=1
  - dmesg shows rdcycle delta=0 on all CPUs

## Code Locations (rdcycle tests)
- /home/undefined/Desktop/paper/02_channels_and_primitives/src/exp_probe_capabilities.c
- historical `counter_check` helpers were removed during the 2026-03-07 repository cleanup because they were unvalidated draft code

## Open Questions
- Why counters do not increment even after M-mode force-enable.
- Whether additional T-Head-specific CSR(s) gate cycle/instret beyond MHPMCR/SHPMCR.
- Whether the timebase/clock source (aclint-mtimer @ 3 MHz) is unrelated to rdcycle.

## Related Docs
- /home/undefined/Desktop/paper/00_board_firmware/README_FLASH_RDcycle.md
- /home/undefined/Desktop/paper/00_board_firmware/PMU_REGISTERS.md
