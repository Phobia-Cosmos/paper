#!/usr/bin/env python3
import csv
import glob
import math
import statistics
import sys
from collections import defaultdict
from pathlib import Path


def avg(vals):
    return sum(vals) / len(vals) if vals else 0.0


def stddev(vals):
    if not vals:
        return 0.0
    m = avg(vals)
    return math.sqrt(sum((v - m) * (v - m) for v in vals) / len(vals))


def main() -> int:
    if len(sys.argv) != 5:
        print(
            "usage: summarize_focus_stability_campaign.py <summary_dir> <out_csv> <out_md> <batch_prefix>",
            file=sys.stderr,
        )
        return 1

    summary_dir = Path(sys.argv[1])
    out_csv = Path(sys.argv[2])
    out_md = Path(sys.argv[3])
    batch_prefix = sys.argv[4]

    by_case = defaultdict(list)

    for fp in sorted(glob.glob(str(summary_dir / f"{batch_prefix}*__*_summary.csv"))):
        name = Path(fp).name
        batch_tag = name.split("__")[0]
        with open(fp, "r", encoding="utf-8") as f:
            for row in csv.DictReader(f):
                case = row.get("case", "")
                if not case.startswith("train_"):
                    continue
                by_case[case].append(
                    {
                        "batch_tag": batch_tag,
                        "delta_mean": float(row.get("delta_avg", 0.0)),
                        "delta_median": float(row.get("delta_median", row.get("delta_avg", 0.0))),
                        "delta_trimmed": float(row.get("delta_trimmed_mean", row.get("delta_avg", 0.0))),
                        "delta_stddev": float(row.get("delta_stddev", 0.0)),
                        "pos_rounds": int(float(row.get("delta_pos_rounds", 0))),
                        "neg_rounds": int(float(row.get("delta_neg_rounds", 0))),
                    }
                )
                break

    out_csv.parent.mkdir(parents=True, exist_ok=True)
    out_md.parent.mkdir(parents=True, exist_ok=True)

    rows = []
    for case, vals in by_case.items():
        medians = [v["delta_median"] for v in vals]
        means = [v["delta_mean"] for v in vals]
        trims = [v["delta_trimmed"] for v in vals]
        pos_batches = sum(1 for x in medians if x > 0.0)
        neg_batches = sum(1 for x in medians if x < 0.0)
        batch_count = len(vals)
        stable_positive = (
            "yes"
            if batch_count > 0
            and statistics.median(medians) > 0.0
            and pos_batches >= math.ceil(0.7 * batch_count)
            else "no"
        )

        rows.append(
            {
                "case": case,
                "batch_count": batch_count,
                "median_of_delta_median": statistics.median(medians) if medians else 0.0,
                "mean_of_delta_median": avg(medians),
                "std_of_delta_median": stddev(medians),
                "min_of_delta_median": min(medians) if medians else 0.0,
                "max_of_delta_median": max(medians) if medians else 0.0,
                "mean_of_delta_mean": avg(means),
                "mean_of_delta_trimmed": avg(trims),
                "positive_batches": pos_batches,
                "negative_batches": neg_batches,
                "stable_positive": stable_positive,
                "batch_medians": ";".join(f"{x:.6f}" for x in medians),
            }
        )

    rows.sort(key=lambda r: r["median_of_delta_median"], reverse=True)

    with open(out_csv, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(
            [
                "case",
                "batch_count",
                "median_of_delta_median",
                "mean_of_delta_median",
                "std_of_delta_median",
                "min_of_delta_median",
                "max_of_delta_median",
                "mean_of_delta_mean",
                "mean_of_delta_trimmed",
                "positive_batches",
                "negative_batches",
                "stable_positive",
                "batch_medians",
            ]
        )
        for r in rows:
            w.writerow(
                [
                    r["case"],
                    r["batch_count"],
                    r["median_of_delta_median"],
                    r["mean_of_delta_median"],
                    r["std_of_delta_median"],
                    r["min_of_delta_median"],
                    r["max_of_delta_median"],
                    r["mean_of_delta_mean"],
                    r["mean_of_delta_trimmed"],
                    r["positive_batches"],
                    r["negative_batches"],
                    r["stable_positive"],
                    r["batch_medians"],
                ]
            )

    with open(out_md, "w", encoding="utf-8") as f:
        f.write("# Focus Stability Campaign Summary\n\n")
        f.write(f"- batch prefix: `{batch_prefix}`\n")
        f.write(f"- summary dir: `{summary_dir}`\n\n")
        f.write(
            "| case | batches | median(delta_median) | mean(delta_median) | std(delta_median) | min | max | mean(delta_mean) | mean(delta_trimmed) | pos batches | neg batches | stable+ |\n"
        )
        f.write("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|\n")
        for r in rows:
            f.write(
                "| {} | {} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {:.6f} | {} | {} | {} |\n".format(
                    r["case"],
                    r["batch_count"],
                    r["median_of_delta_median"],
                    r["mean_of_delta_median"],
                    r["std_of_delta_median"],
                    r["min_of_delta_median"],
                    r["max_of_delta_median"],
                    r["mean_of_delta_mean"],
                    r["mean_of_delta_trimmed"],
                    r["positive_batches"],
                    r["negative_batches"],
                    r["stable_positive"],
                )
            )

        f.write("\n## Raw Batch Medians\n\n")
        for r in rows:
            f.write(f"- {r['case']}: `{r['batch_medians']}`\n")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
