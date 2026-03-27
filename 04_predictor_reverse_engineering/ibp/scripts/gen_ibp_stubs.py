#!/usr/bin/env python3
import argparse
from pathlib import Path


def align_to_pow2_bits(v: int) -> int:
    if v <= 0 or (v & (v - 1)) != 0:
        raise ValueError("align must be a positive power of two")
    bits = 0
    while v > 1:
        bits += 1
        v >>= 1
    return bits


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--targets", type=int, default=512)
    ap.add_argument("--sites", type=int, default=256)
    ap.add_argument("--align", type=int, default=64)
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()

    if args.targets < 4:
        raise ValueError("--targets must be >= 4")
    if args.sites < 4:
        raise ValueError("--sites must be >= 4")

    align_pow = align_to_pow2_bits(args.align)

    lines = []
    lines.append("/* Auto-generated. Do not edit manually. */")
    lines.append(".text")

    # Targets: uint64_t target(uint64_t x)
    for i in range(args.targets):
        imm = (i % 251) + 1  # keep addi immediate small and non-zero
        lines.append(f".p2align {align_pow}")
        lines.append(f".global ibp_target_{i}")
        lines.append(f".type ibp_target_{i}, @function")
        lines.append(f"ibp_target_{i}:")
        lines.append(f"  addi a0, a0, {imm}")
        lines.append("  ret")
        lines.append("")

    # Call sites: uint64_t site(fn, x)
    # a0=fn ptr, a1=x
    # Returns fn(x) in a0.
    for i in range(args.sites):
        lines.append(f".p2align {align_pow}")
        lines.append(f".global ibp_site_{i}")
        lines.append(f".type ibp_site_{i}, @function")
        lines.append(f"ibp_site_{i}:")
        lines.append("  addi sp, sp, -16")
        lines.append("  sd ra, 8(sp)")
        lines.append("  mv t0, a0")
        lines.append("  mv a0, a1")
        lines.append("  jalr ra, t0, 0")
        lines.append("  ld ra, 8(sp)")
        lines.append("  addi sp, sp, 16")
        lines.append("  ret")
        lines.append("")

    lines.append(".section .rodata")
    lines.append(f".p2align {align_pow}")

    lines.append(".global ibp_target_count")
    lines.append("ibp_target_count:")
    lines.append(f"  .dword {args.targets}")
    lines.append("")

    lines.append(".global ibp_site_count")
    lines.append("ibp_site_count:")
    lines.append(f"  .dword {args.sites}")
    lines.append("")

    lines.append(".global ibp_target_table")
    lines.append("ibp_target_table:")
    for i in range(args.targets):
        lines.append(f"  .dword ibp_target_{i}")
    lines.append("")

    lines.append(".global ibp_site_table")
    lines.append("ibp_site_table:")
    for i in range(args.sites):
        lines.append(f"  .dword ibp_site_{i}")

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(lines) + "\n", encoding="ascii")


if __name__ == "__main__":
    main()
