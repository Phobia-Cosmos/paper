#!/usr/bin/env python3
import argparse
from pathlib import Path


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--count", type=int, default=1536)
    ap.add_argument("--align", type=int, default=64)
    ap.add_argument("--branch-offset", type=int, default=32)
    ap.add_argument("--prefix", type=str, default="btb_slot")
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()

    n = args.count
    align = args.align
    branch_offset = args.branch_offset
    prefix = args.prefix

    if n <= 0:
        raise ValueError("count must be positive")
    if align <= 0 or (align & (align - 1)) != 0:
        raise ValueError("align must be a power of two")
    if branch_offset < 0 or branch_offset >= align:
        raise ValueError("branch-offset must be within one stub")
    if branch_offset % 4 != 0:
        raise ValueError("branch-offset must be 4-byte aligned for this generator")

    align_pow = align.bit_length() - 1
    nop_count = branch_offset // 4

    lines = []
    lines.append("/* Auto-generated. Do not edit manually. */")
    lines.append(".text")
    lines.append(f".p2align {align_pow}")
    lines.append(f".global {prefix}_common_target")
    lines.append(f".type {prefix}_common_target, @function")
    lines.append(f"{prefix}_common_target:")
    lines.append("  addi a0, a0, 1")
    lines.append("  ret")
    lines.append("")

    for i in range(n):
        lines.append(f".p2align {align_pow}")
        lines.append(f".global {prefix}_stub_{i}")
        lines.append(f".type {prefix}_stub_{i}, @function")
        lines.append(f"{prefix}_stub_{i}:")
        for _ in range(nop_count):
            lines.append("  nop")
        lines.append(f"  j {prefix}_common_target")
        lines.append("")

    for i in range(n):
        lines.append(f".p2align {align_pow}")
        lines.append(f".global {prefix}_repeat_{i}")
        lines.append(f".type {prefix}_repeat_{i}, @function")
        lines.append(f"{prefix}_repeat_{i}:")
        lines.append("  addi sp, sp, -16")
        lines.append("  sd ra, 8(sp)")
        lines.append("  beqz a1, 2f")
        lines.append("1:")
        lines.append(f"  jal {prefix}_stub_{i}")
        lines.append("  addi a1, a1, -1")
        lines.append("  bnez a1, 1b")
        lines.append("2:")
        lines.append("  ld ra, 8(sp)")
        lines.append("  addi sp, sp, 16")
        lines.append("  ret")
        lines.append("")

    lines.append(".section .rodata")
    lines.append(f".p2align {align_pow}")
    lines.append(f".global {prefix}_stub_count")
    lines.append(f"{prefix}_stub_count:")
    lines.append(f"  .dword {n}")
    lines.append("")
    lines.append(f".global {prefix}_stub_table")
    lines.append(f"{prefix}_stub_table:")
    for i in range(n):
        lines.append(f"  .dword {prefix}_stub_{i}")
    lines.append("")
    lines.append(f".global {prefix}_repeat_table")
    lines.append(f"{prefix}_repeat_table:")
    for i in range(n):
        lines.append(f"  .dword {prefix}_repeat_{i}")

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(lines) + "\n", encoding="ascii")


if __name__ == "__main__":
    main()
