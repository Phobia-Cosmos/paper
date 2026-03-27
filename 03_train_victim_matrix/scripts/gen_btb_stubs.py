#!/usr/bin/env python3
import argparse
from pathlib import Path


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--count", type=int, default=1536)
    ap.add_argument("--align", type=int, default=64)
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()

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
    lines.append(f".p2align {align_pow}")
    lines.append(".global btb_common_target")
    lines.append(".type btb_common_target, @function")
    lines.append("btb_common_target:")
    lines.append("  addi a0, a0, 1")
    lines.append("  ret")
    lines.append("")

    for i in range(n):
        lines.append(f".p2align {align_pow}")
        lines.append(f".global btb_stub_{i}")
        lines.append(f".type btb_stub_{i}, @function")
        lines.append(f"btb_stub_{i}:")
        lines.append("  j btb_common_target")
        lines.append("")

    lines.append(".section .rodata")
    lines.append(f".p2align {align_pow}")
    lines.append(".global btb_stub_count")
    lines.append("btb_stub_count:")
    lines.append(f"  .dword {n}")
    lines.append("")
    lines.append(".global btb_stub_table")
    lines.append("btb_stub_table:")
    for i in range(n):
        lines.append(f"  .dword btb_stub_{i}")

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(lines) + "\n", encoding="ascii")


if __name__ == "__main__":
    main()
