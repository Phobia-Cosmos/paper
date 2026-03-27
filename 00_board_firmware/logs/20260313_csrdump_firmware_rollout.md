# 2026-03-13 OpenSBI CSR-dump firmware rollout

## Firmware image
- Source tree: `00_board_firmware/revyos-opensbi`
- Output image: `00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-csrdump-20260313`
- SHA256: `13afd22a418875bbd34f8b725fda4570536091fa6be1cba9906cea2a7c562c1d`

## Board replacement
- Board host: `lab-riscv`
- Previous `/boot/fw_dynamic.bin` SHA256: `bd2f23c981942636bac76180d00d87500048a6a79afab5013d063a8c3e37e63d`
- Backup on board: `/boot/fw_dynamic.bin.bak.before_csrdump_20260313`
- Current `/boot/fw_dynamic.bin` SHA256: `13afd22a418875bbd34f8b725fda4570536091fa6be1cba9906cea2a7c562c1d`

## Boot-log capture
OpenSBI early console output was **not** retained in Linux `journalctl`/`dmesg` on this board.
The CSR dump was captured from the physical serial console `/dev/ttyUSB0` during reboot.

- Raw capture: `00_board_firmware/logs/lab_riscv_boot_csrdump_20260313_retry1.log`
- Sanitized capture: `00_board_firmware/logs/lab_riscv_boot_csrdump_20260313_retry1.sanitized.log`

## Key captured values
The following values were captured cleanly from the second boot in the sanitized serial log:

- `mcpuid = 0x90c090d` (perf-before line)
- `smpen/msmpr = 0x1`
- `mccr2 = 0xe2490009`
- `mhcr = 0x17f`
- `mxstatus = 0xc0638000`
- `mhint = 0x66e30c`
- `mhint2 = 0x420000`
- `mhint4 = 0x410`
- `mcounteren = 0xffffffff`
- `mcountinhibit = 0xfffffff0`
- `scounteren = 0xf`
- `mcounterwen = 0xd`
- `mhpmcr = 0x2c03`
- `mhpmsr = 0x2c02`
- `mhpmer = 0xfffffffffffffffe`
- `mvendorid = 0x5b7`
- `marchid = 0x0`
- `mimpid = 0x0`
- `mhartid = 0x0`
- `misa = 0x8000000000b4112d`
- `mstatus = 0x8000000a00006000`
- `mideleg = 0x20222`
- `mie = 0x8`
- `mip = 0x0`
- `mscratch = 0x4d000`
- `mepc = 0xeec4`
- `mcause = 0x2`
- `mcycle = 0x26`
- `minstret = 0x4`
- `mcor = 0x3`
- `mrvbr = 0xffffd00000`
- `mhint3 = 0x10404040`
- `mraddr = 0x0`
- `mexstatus = 0x0`
- `mteecfg = 0x5a`
- `mzoneid = 0x0`
- `ml2cpid = 0x0`
- `mdtcmcr = 0x0`
- `usp = 0x0`
- `mcins = 0x0`
- `mcindex = 0x0`
- `mcdata0 = 0x0`
- `mcdata1 = 0x0`
- `mbeaddr = 0x0`
- `mapbaddr = 0xffffffffd8000000` (captured from custom CSR dump line; line is partially interleaved but the value is visible)

## Notes
- `menvcfg`, `mcyclecfg`, and `minstretcfg` trap in the dump path on this board, which is itself useful information.
- Some lines in the raw serial capture are interleaved/corrupted because multiple harts print during boot.
- `mcpuid` from the cleanest line is the early `perf before` value `0x90c090d`. The later custom-dump line around CSR `0xfc0` is partially interleaved and should not be treated as authoritative without a cleaner hart0-only rerun.
- If we want a cleaner dump next, the firmware should gate all debug printing to `hart0` only inside `thead_force_counters()` as well, not only inside the new CSR-dump helper.
