#!/usr/bin/env python3
import csv
import sys
from pathlib import Path


def load_rows(path: Path):
    rows = {}
    with open(path, "r", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            rows[row["case"]] = row
    return rows


def main() -> int:
    if len(sys.argv) != 4:
        print("usage: compare_branch_icache_trace.py <on_summary.csv> <off_summary.csv> <out_md>", file=sys.stderr)
        return 1

    on_path = Path(sys.argv[1])
    off_path = Path(sys.argv[2])
    out_md = Path(sys.argv[3])

    on_rows = load_rows(on_path)
    off_rows = load_rows(off_path)
    cases = sorted(set(on_rows) | set(off_rows))

    out_md.parent.mkdir(parents=True, exist_ok=True)
    with open(out_md, "w", encoding="utf-8") as f:
        f.write("# Branch ICache Trace Compare\n\n")
        f.write(f"- on : `{on_path}`\n")
        f.write(f"- off: `{off_path}`\n\n")
        f.write("| case | on delta(c-a) | off delta(c-a) | on ratio(a/c) | off ratio(a/c) |\n")
        f.write("|---|---:|---:|---:|---:|\n")
        for case in cases:
            on = on_rows.get(case)
            off = off_rows.get(case)
            f.write(
                "| {} | {} | {} | {} | {} |\n".format(
                    case,
                    on["delta_avg"] if on else "NA",
                    off["delta_avg"] if off else "NA",
                    on["ratio_avg"] if on else "NA",
                    off["ratio_avg"] if off else "NA",
                )
            )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
