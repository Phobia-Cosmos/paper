#!/usr/bin/env python3
import argparse
from pathlib import Path


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--count", type=int, default=1536)
    ap.add_argument("--align", type=int, default=64)
    ap.add_argument("--offset-cycle", type=int, default=4)
    ap.add_argument("--offset-step", type=int, default=8)
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()

    if args.offset_cycle <= 0:
        raise ValueError("offset-cycle must be positive")
    if args.offset_step <= 0:
        raise ValueError("offset-step must be positive")

    n = args.count
    align_pow = 0
    v = args.align
    while v > 1:
        if v % 2 != 0:
            raise ValueError("align must be power of two")
        align_pow += 1
        v //= 2

    lines = []
    lines.append("/* Auto-generated. Do not edit manually. */")
    lines.append(".text")

    for i in range(n):
        branch_off = (i % args.offset_cycle) * args.offset_step
        lines.append(f".p2align {align_pow}")
        lines.append(f".global bht_stub_{i}")
        lines.append(f".type bht_stub_{i}, @function")
        lines.append(f"bht_stub_{i}:")
        if branch_off:
            if branch_off % 4 != 0:
                raise ValueError("branch offset must stay 4-byte aligned")
            lines.append(f"  .rept {branch_off // 4}")
            lines.append("  nop")
            lines.append("  .endr")
        lines.append(f"  beqz a1, .Lbht_nt_{i}")
        lines.append("  addi a0, a0, 1")
        lines.append("  ret")
        lines.append(f".Lbht_nt_{i}:")
        lines.append("  addi a0, a0, 3")
        lines.append("  ret")
        lines.append("")

    lines.append(".section .rodata")
    lines.append(f".p2align {align_pow}")
    lines.append(".global bht_stub_count")
    lines.append("bht_stub_count:")
    lines.append(f"  .dword {n}")
    lines.append("")
    lines.append(".global bht_stub_table")
    lines.append("bht_stub_table:")
    for i in range(n):
        lines.append(f"  .dword bht_stub_{i}")

    lines.append("")
    lines.append(".global bht_branch_offset_table")
    lines.append("bht_branch_offset_table:")
    for i in range(n):
        branch_off = (i % args.offset_cycle) * args.offset_step
        lines.append(f"  .byte {branch_off}")

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(lines) + "\n", encoding="ascii")


if __name__ == "__main__":
    main()
