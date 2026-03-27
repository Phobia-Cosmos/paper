#!/usr/bin/env python3
import csv
import glob
import math
import sys
from collections import defaultdict
from pathlib import Path


def avg(vals):
    return sum(vals) / len(vals) if vals else 0.0


def med(vals):
    if not vals:
        return 0.0
    s = sorted(vals)
    n = len(s)
    mid = n // 2
    if n % 2:
        return s[mid]
    return (s[mid - 1] + s[mid]) / 2.0


def trimmed_mean(vals):
    if not vals:
        return 0.0
    s = sorted(vals)
    n = len(s)
    if n < 5:
        return avg(s)
    k = max(1, int(n * 0.2))
    if (2 * k) >= n:
        return avg(s)
    return avg(s[k : n - k])


def stddev(vals):
    if not vals:
        return 0.0
    m = avg(vals)
    return math.sqrt(sum((v - m) * (v - m) for v in vals) / len(vals))


def aggregate_rows(rows):
    deltas = [r["delta"] for r in rows]
    p50_deltas = [r["control_p50"] - r["attack_p50"] for r in rows]
    p90_deltas = [r["control_p90"] - r["attack_p90"] for r in rows]
    return {
        "count": len(rows),
        "control_mean_avg": avg([r["control_mean"] for r in rows]),
        "attack_mean_avg": avg([r["attack_mean"] for r in rows]),
        "delta_avg": avg(deltas),
        "delta_median": med(deltas),
        "delta_trimmed_mean": trimmed_mean(deltas),
        "delta_stddev": stddev(deltas),
        "delta_min": min(deltas) if deltas else 0.0,
        "delta_max": max(deltas) if deltas else 0.0,
        "delta_pos_rounds": sum(1 for d in deltas if d > 0.0),
        "delta_neg_rounds": sum(1 for d in deltas if d < 0.0),
        "ratio_avg": avg([r["ratio"] for r in rows]),
        "control_p50_avg": avg([r["control_p50"] for r in rows]),
        "attack_p50_avg": avg([r["attack_p50"] for r in rows]),
        "delta_p50_avg": avg(p50_deltas),
        "delta_p50_median": med(p50_deltas),
        "delta_p50_pos_rounds": sum(1 for d in p50_deltas if d > 0.0),
        "delta_p50_neg_rounds": sum(1 for d in p50_deltas if d < 0.0),
        "control_p90_avg": avg([r["control_p90"] for r in rows]),
        "attack_p90_avg": avg([r["attack_p90"] for r in rows]),
        "delta_p90_avg": avg(p90_deltas),
        "delta_p90_median": med(p90_deltas),
        "delta_p90_pos_rounds": sum(1 for d in p90_deltas if d > 0.0),
        "delta_p90_neg_rounds": sum(1 for d in p90_deltas if d < 0.0),
    }


def main() -> int:
    if len(sys.argv) != 4:
        print("usage: summarize_branch_icache_trace.py <raw_dir> <out_csv> <out_md>", file=sys.stderr)
        return 1

    raw_dir = Path(sys.argv[1])
    out_csv = Path(sys.argv[2])
    out_md = Path(sys.argv[3])

    rows_by_case = defaultdict(list)
    perf_rows_by_metric = defaultdict(list)
    addr_rows = {}
    meta = {}

    for fp in sorted(glob.glob(str(raw_dir / "*.csv"))):
        with open(fp, "r", encoding="utf-8") as f:
            for row in csv.reader(f):
                if not row:
                    continue
                if row[0] == "meta" and len(row) >= 3:
                    meta[row[1]] = row[2]
                elif row[0] == "addr" and len(row) >= 3:
                    addr_rows[row[1]] = row[2]
                elif row[0] == "case" and len(row) >= 10 and row[1] != "name":
                    rows_by_case[row[1]].append(
                        {
                            "control_mean": float(row[2]),
                            "attack_mean": float(row[3]),
                            "delta": float(row[4]),
                            "ratio": float(row[5]),
                            "control_p50": float(row[6]),
                            "attack_p50": float(row[7]),
                            "control_p90": float(row[8]),
                            "attack_p90": float(row[9]),
                        }
                    )
                elif row[0] == "perf_case" and len(row) >= 10 and row[1] != "metric":
                    perf_rows_by_metric[row[1]].append(
                        {
                            "control_mean": float(row[2]),
                            "attack_mean": float(row[3]),
                            "delta": float(row[4]),
                            "ratio": float(row[5]),
                            "control_p50": float(row[6]),
                            "attack_p50": float(row[7]),
                            "control_p90": float(row[8]),
                            "attack_p90": float(row[9]),
                        }
                    )

    out_csv.parent.mkdir(parents=True, exist_ok=True)
    out_md.parent.mkdir(parents=True, exist_ok=True)

    with open(out_csv, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(
            [
                "case",
                "count",
                "control_mean_avg",
                "attack_mean_avg",
                "delta_avg",
                "delta_median",
                "delta_trimmed_mean",
                "delta_stddev",
                "delta_min",
                "delta_max",
                "delta_pos_rounds",
                "delta_neg_rounds",
                "ratio_avg",
                "control_p50_avg",
                "attack_p50_avg",
                "delta_p50_avg",
                "delta_p50_median",
                "delta_p50_pos_rounds",
                "delta_p50_neg_rounds",
                "control_p90_avg",
                "attack_p90_avg",
                "delta_p90_avg",
                "delta_p90_median",
                "delta_p90_pos_rounds",
                "delta_p90_neg_rounds",
            ]
        )
        for case in sorted(rows_by_case):
            agg = aggregate_rows(rows_by_case[case])
            w.writerow(
                [
                    case,
                    agg["count"],
                    agg["control_mean_avg"],
                    agg["attack_mean_avg"],
                    agg["delta_avg"],
                    agg["delta_median"],
                    agg["delta_trimmed_mean"],
                    agg["delta_stddev"],
                    agg["delta_min"],
                    agg["delta_max"],
                    agg["delta_pos_rounds"],
                    agg["delta_neg_rounds"],
                    agg["ratio_avg"],
                    agg["control_p50_avg"],
                    agg["attack_p50_avg"],
                    agg["delta_p50_avg"],
                    agg["delta_p50_median"],
                    agg["delta_p50_pos_rounds"],
                    agg["delta_p50_neg_rounds"],
                    agg["control_p90_avg"],
                    agg["attack_p90_avg"],
                    agg["delta_p90_avg"],
                    agg["delta_p90_median"],
                    agg["delta_p90_pos_rounds"],
                    agg["delta_p90_neg_rounds"],
                ]
            )
        if perf_rows_by_metric:
            w.writerow([])
            w.writerow(
                [
                    "perf_metric",
                    "count",
                    "control_mean_avg",
                    "attack_mean_avg",
                    "delta_avg",
                    "delta_median",
                    "delta_trimmed_mean",
                    "delta_stddev",
                    "delta_min",
                    "delta_max",
                    "delta_pos_rounds",
                    "delta_neg_rounds",
                    "ratio_avg",
                    "control_p50_avg",
                    "attack_p50_avg",
                    "delta_p50_avg",
                    "delta_p50_median",
                    "delta_p50_pos_rounds",
                    "delta_p50_neg_rounds",
                    "control_p90_avg",
                    "attack_p90_avg",
                    "delta_p90_avg",
                    "delta_p90_median",
                    "delta_p90_pos_rounds",
                    "delta_p90_neg_rounds",
                ]
            )
            for metric in sorted(perf_rows_by_metric):
                agg = aggregate_rows(perf_rows_by_metric[metric])
                w.writerow(
                    [
                        metric,
                        agg["count"],
                        agg["control_mean_avg"],
                        agg["attack_mean_avg"],
                        agg["delta_avg"],
                        agg["delta_median"],
                        agg["delta_trimmed_mean"],
                        agg["delta_stddev"],
                        agg["delta_min"],
                        agg["delta_max"],
                        agg["delta_pos_rounds"],
                        agg["delta_neg_rounds"],
                        agg["ratio_avg"],
                        agg["control_p50_avg"],
                        agg["attack_p50_avg"],
                        agg["delta_p50_avg"],
                        agg["delta_p50_median"],
                        agg["delta_p50_pos_rounds"],
                        agg["delta_p50_neg_rounds"],
                        agg["control_p90_avg"],
                        agg["attack_p90_avg"],
                        agg["delta_p90_avg"],
                        agg["delta_p90_median"],
                        agg["delta_p90_pos_rounds"],
                        agg["delta_p90_neg_rounds"],
                    ]
                )

    with open(out_md, "w", encoding="utf-8") as f:
        f.write(f"# Summary: {raw_dir.name}\n\n")
        if meta:
            f.write("## Meta\n\n")
            for k in sorted(meta):
                f.write(f"- {k}: `{meta[k]}`\n")
            f.write("\n")

        if addr_rows:
            f.write("## Address Layout\n\n")
            for k in sorted(addr_rows):
                f.write(f"- {k}: `{addr_rows[k]}`\n")
            f.write("\n")

        f.write("## Cases\n\n")
        f.write(
            "| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |\n"
        )
        f.write("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n")
        for case in sorted(rows_by_case):
            agg = aggregate_rows(rows_by_case[case])
            f.write(
                "| {} | {} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {} | {} | {:.6f} | {:.6f} | {}/{} | {:.6f} |\n".format(
                    case,
                    agg["count"],
                    agg["control_mean_avg"],
                    agg["attack_mean_avg"],
                    agg["delta_avg"],
                    agg["delta_median"],
                    agg["delta_trimmed_mean"],
                    agg["delta_stddev"],
                    agg["delta_pos_rounds"],
                    agg["delta_neg_rounds"],
                    agg["delta_p50_avg"],
                    agg["delta_p50_median"],
                    agg["delta_p50_pos_rounds"],
                    agg["delta_p50_neg_rounds"],
                    agg["ratio_avg"],
                )
            )

        if perf_rows_by_metric:
            f.write("\n## Perf Corroboration\n\n")
            f.write(
                "| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |\n"
            )
            f.write("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n")
            for metric in sorted(perf_rows_by_metric):
                agg = aggregate_rows(perf_rows_by_metric[metric])
                f.write(
                    "| {} | {} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {} | {} | {:.6f} | {:.6f} | {}/{} | {:.6f} |\n".format(
                        metric,
                        agg["count"],
                        agg["control_mean_avg"],
                        agg["attack_mean_avg"],
                        agg["delta_avg"],
                        agg["delta_median"],
                        agg["delta_trimmed_mean"],
                        agg["delta_stddev"],
                        agg["delta_pos_rounds"],
                        agg["delta_neg_rounds"],
                        agg["delta_p50_avg"],
                        agg["delta_p50_median"],
                        agg["delta_p50_pos_rounds"],
                        agg["delta_p50_neg_rounds"],
                        agg["ratio_avg"],
                    )
                )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
