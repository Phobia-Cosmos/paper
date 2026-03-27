# Post-Reboot Recovery and Matrix Rerun (2026-03-13)

## Purpose
Recover board connectivity after SSH drop, then rerun full 25-case IF matrix under the current no-way-predict/no-prefetch firmware.

## Recovery Actions
1. Rebooted board via SSH:
   - `ssh lab-riscv "echo debian | sudo -S reboot"`
2. Waited 30 seconds and polled SSH until online.
3. Verified WLAN connectivity:
   - `GENERAL.STATE:100 (connected)`
   - `GENERAL.CONNECTION:TP-511a`
4. Disabled Wi-Fi power-save at NetworkManager level:
   - `nmcli connection modify 'TP-511a' 802-11-wireless.powersave 2`
   - verified: `802-11-wireless.powersave: 2 (disable)`

Recovery log:
- `00_board_firmware/logs/lab_riscv_recover_reboot_wifi_20260313_2.log`

## Firmware Verification
Active firmware hash on board:
- `/boot/fw_dynamic.bin`
- `bdf6d61d6afa51b5bea174ab1b63df0d01bbb2ef6cbf0f4c5b2ee8361c6b43bb`

## Matrix Rerun
Command:
- `bash 03_train_victim_matrix/scripts/run_full_if_matrix_sweep.sh lab-riscv full_if_matrix_screen_20260313_nowp_noprefetch_postreboot 24 6 1024 128 2 auto`

Outputs:
- Summary CSV:
  - `03_train_victim_matrix/results/full_if_matrix_20260309/summary/full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_summary.csv`
- Summary MD:
  - `03_train_victim_matrix/results/full_if_matrix_20260309/summary/full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_summary.md`

## Quick Observation
Top positive `delta_control_minus_attack` in post-reboot run:
- `train_nonbranch__victim_conditional`: `+10.1667`
- `train_direct__victim_ret`: `+4.5417`
- `train_conditional__victim_conditional`: `+4.1667`

Most negative in post-reboot run:
- `train_conditional__victim_ret`: `-4.4375`
- `train_nonbranch__victim_indirect`: `-3.2708`
- `train_indirect__victim_indirect`: `-2.6250`

## Note on Stability
This sweep uses `rounds=2` per case, so variance is still high between runs. Use higher rounds for any final claim.
