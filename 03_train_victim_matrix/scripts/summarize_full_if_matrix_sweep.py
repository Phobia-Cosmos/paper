#!/usr/bin/env python3
import csv
import glob
import sys
from pathlib import Path


def fget(row: dict, *keys: str, default: float = 0.0) -> float:
    for k in keys:
        if k in row and row[k] not in ("", None):
            try:
                return float(row[k])
            except ValueError:
                pass
    return default


def main() -> int:
    if len(sys.argv) not in (4, 5):
        print("usage: summarize_full_if_matrix_sweep.py <summary_dir> <out_csv> <out_md> [prefix]", file=sys.stderr)
        return 1

    summary_dir = Path(sys.argv[1])
    out_csv = Path(sys.argv[2])
    out_md = Path(sys.argv[3])
    prefix = sys.argv[4] if len(sys.argv) == 5 else ""
    rows = []

    for fp in sorted(glob.glob(str(summary_dir / "*_summary.csv"))):
        name = Path(fp).name
        if prefix and not name.startswith(prefix):
            continue
        with open(fp, "r", encoding="utf-8") as f:
            for row in csv.DictReader(f):
                case = row.get("case", "")
                if case.startswith("train_"):
                    rows.append(
                        {
                            "case": case,
                            "count": int(fget(row, "count")),
                            "control_mean": fget(row, "control_mean_avg", "control_mean"),
                            "attack_mean": fget(row, "attack_mean_avg", "attack_mean"),
                            "delta_mean": fget(row, "delta_avg", "delta_control_minus_attack"),
                            "delta_median": fget(row, "delta_median", "delta_avg", "delta_control_minus_attack"),
                            "delta_trimmed_mean": fget(row, "delta_trimmed_mean", "delta_avg", "delta_control_minus_attack"),
                            "delta_stddev": fget(row, "delta_stddev"),
                            "delta_pos_rounds": int(fget(row, "delta_pos_rounds")),
                            "delta_neg_rounds": int(fget(row, "delta_neg_rounds")),
                            "ratio_mean": fget(row, "ratio_avg", "ratio_attack_over_control"),
                            "summary_csv": name,
                        }
                    )
                    break

    rows.sort(key=lambda r: r["delta_median"], reverse=True)
    out_csv.parent.mkdir(parents=True, exist_ok=True)
    out_md.parent.mkdir(parents=True, exist_ok=True)

    with open(out_csv, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(
            [
                "case",
                "count",
                "control_mean",
                "attack_mean",
                "delta_mean_control_minus_attack",
                "delta_median_control_minus_attack",
                "delta_trimmed_mean_control_minus_attack",
                "delta_stddev",
                "delta_pos_rounds",
                "delta_neg_rounds",
                "ratio_mean_attack_over_control",
                "summary_csv",
            ]
        )
        for r in rows:
            w.writerow(
                [
                    r["case"],
                    r["count"],
                    r["control_mean"],
                    r["attack_mean"],
                    r["delta_mean"],
                    r["delta_median"],
                    r["delta_trimmed_mean"],
                    r["delta_stddev"],
                    r["delta_pos_rounds"],
                    r["delta_neg_rounds"],
                    r["ratio_mean"],
                    r["summary_csv"],
                ]
            )

    with open(out_md, "w", encoding="utf-8") as f:
        f.write(f"# Full IF Matrix Sweep Summary: {summary_dir.name}\n\n")
        f.write(
            "| rank | case | count | control mean | attack mean | delta mean(c-a) | delta median(c-a) | trim-mean(c-a) | std | pos | neg | ratio(a/c) | summary |\n"
        )
        f.write("|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|\n")
        for idx, r in enumerate(rows, start=1):
            f.write(
                "| {} | {} | {} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {} | {} | {:.6f} | {} |\n".format(
                    idx,
                    r["case"],
                    r["count"],
                    r["control_mean"],
                    r["attack_mean"],
                    r["delta_mean"],
                    r["delta_median"],
                    r["delta_trimmed_mean"],
                    r["delta_stddev"],
                    r["delta_pos_rounds"],
                    r["delta_neg_rounds"],
                    r["ratio_mean"],
                    r["summary_csv"],
                )
            )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
