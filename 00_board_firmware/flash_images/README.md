# Flash Images

This directory stores preserved firmware binaries used for board bring-up and predictor A/B testing.

## Review focus

Review this directory only to understand which image variants were kept and why.
Do not diff the binaries themselves during normal code review.

## Main groups

- `fw_dynamic.bin.*` - OpenSBI variants used on the board
- `u-boot-with-spl-*.bin` - preserved U-Boot images
- `iw-single-line.bin` - helper image used during SPI flashing
