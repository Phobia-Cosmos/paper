#!/usr/bin/env python3

import re
import sys
from pathlib import Path


def parse_blocks(text: str):
    lines = text.splitlines()
    out = []
    i = 0
    while i < len(lines):
        line = lines[i].strip()
        if (not line or line.startswith("rdcycle self-check") or
                line.startswith("config ") or
                line.startswith("line_a=") or
                line.startswith("calibration ") or
                line.startswith("=====") or
                line.startswith("BTB-flush-feasibility") or
                line.startswith("done ")):
            i += 1
            continue
        if i + 6 < len(lines) and lines[i + 1].strip().startswith("target_mean_cycles"):
            block = {"label": line}
            for j in range(1, 7):
                k, v = [x.strip() for x in lines[i + j].split("=", 1)]
                block[k] = v
            out.append(block)
            i += 7
            continue
        i += 1
    return out


def main():
    if len(sys.argv) != 2:
        print(f"usage: {Path(sys.argv[0]).name} LOGFILE", file=sys.stderr)
        return 1
    p = Path(sys.argv[1])
    text = p.read_text(encoding="utf-8", errors="replace")
    blocks = parse_blocks(text)
    print(f"log: {p}")
    for b in blocks:
        print(f"- {b['label']}")
        print(f"    {b['target_mean_cycles']}")
        print(f"    {b['control_mean_cycles']}")
        print(f"    {b['delta_mean_cycles']}")
        print(f"    {b['delta_hit_rate']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
