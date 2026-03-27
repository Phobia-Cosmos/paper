# 00 Board Firmware

This directory keeps only the board-specific firmware path for the TH1520 / C910 board.

## Contents

- `flash_images/` — preserved bootable images used for A/B firmware testing
- `opensbi/` — upstream OpenSBI source kept for comparison
- `thead-opensbi/` — T-Head fork kept for comparison
- `revyos-opensbi/` — active RevyOS-based OpenSBI tree used in the board work
- `mkimg-th1520/` — board image generation helper
- `notes/` — manual excerpts and local C910 register/instruction notes
- `logs/boot.log` — captured boot log
- `README_FLASH_RDcycle.md`, `STATUS_RDcycle.md`, `C910_PMU_DEBUG_FALLBACK.md`, `PMU_REGISTERS.md` — firmware/PMU debugging notes

## Cleanup choice

Kept:
- all OpenSBI trees and flashable images, because predictor enable/disable and counter gating were part of the experiment path

Removed:
- `thead-u-boot/`, because the current workflow only needs the preserved U-Boot binaries in `flash_images/`, not the full source/build tree

## Review focus

Primary review targets here are the handwritten notes and preserved firmware variants:
- `README_FLASH_RDcycle.md`
- `STATUS_RDcycle.md`
- `flash_images/`
- `notes/`

The OpenSBI source trees are retained as vendor/reference material, not as the first review target.
