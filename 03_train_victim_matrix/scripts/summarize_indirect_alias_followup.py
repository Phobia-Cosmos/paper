#!/usr/bin/env python3
import csv
import glob
import math
import sys
from pathlib import Path


def round_sort_key(path_str: str):
    name = Path(path_str).name
    stem = name.rsplit(".", 1)[0]
    if "_round" in stem:
        prefix, suffix = stem.rsplit("_round", 1)
        if suffix.isdigit():
            return (prefix, int(suffix))
    return (stem, 0)


def avg(vals):
    return sum(vals) / len(vals) if vals else 0.0


def med(vals):
    if not vals:
        return 0.0
    s = sorted(vals)
    n = len(s)
    m = n // 2
    return s[m] if (n % 2) else (s[m - 1] + s[m]) / 2.0


def stddev(vals):
    if not vals:
        return 0.0
    m = avg(vals)
    return math.sqrt(sum((v - m) * (v - m) for v in vals) / len(vals))


def main() -> int:
    if len(sys.argv) != 4:
        print("usage: summarize_indirect_alias_followup.py <raw_dir> <out_csv> <out_md>", file=sys.stderr)
        return 1

    raw_dir = Path(sys.argv[1])
    out_csv = Path(sys.argv[2])
    out_md = Path(sys.argv[3])

    rounds = []
    case_name = ""

    for fp in sorted(glob.glob(str(raw_dir / "*.csv")), key=round_sort_key):
        arms = {}
        metrics = {}
        with open(fp, "r", encoding="utf-8") as f:
            for row in csv.reader(f):
                if not row:
                    continue
                if row[0] == "meta" and len(row) >= 3 and row[1] == "case":
                    case_name = row[2]
                elif row[0] == "arm" and len(row) >= 9 and row[1] != "name":
                    arms[row[1]] = {
                        "mean": float(row[2]),
                        "p50": float(row[3]),
                        "p90": float(row[4]),
                    }
                elif row[0] == "metric" and len(row) >= 3 and row[1] != "name":
                    metrics[row[1]] = float(row[2])
        if {"control", "negative", "positive"} <= set(arms):
            rounds.append({"file": Path(fp).name, "arms": arms, "metrics": metrics})

    if not rounds:
        print("no round data parsed", file=sys.stderr)
        return 1

    pos_adv_neg = [r["metrics"].get("pos_adv_vs_neg_mean", 0.0) for r in rounds]
    pos_adv_ctrl = [r["metrics"].get("pos_adv_vs_ctrl_mean", 0.0) for r in rounds]
    neg_adv_ctrl = [r["metrics"].get("neg_adv_vs_ctrl_mean", 0.0) for r in rounds]
    pos_adv_neg_p50 = [r["metrics"].get("pos_adv_vs_neg_p50", 0.0) for r in rounds]
    pos_adv_ctrl_p50 = [r["metrics"].get("pos_adv_vs_ctrl_p50", 0.0) for r in rounds]

    out_csv.parent.mkdir(parents=True, exist_ok=True)
    out_md.parent.mkdir(parents=True, exist_ok=True)

    with open(out_csv, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow([
            "case",
            "count",
            "control_mean_avg",
            "negative_mean_avg",
            "positive_mean_avg",
            "pos_adv_vs_neg_mean_avg",
            "pos_adv_vs_neg_mean_median",
            "pos_adv_vs_neg_mean_stddev",
            "pos_adv_vs_neg_pos_rounds",
            "pos_adv_vs_neg_neg_rounds",
            "pos_adv_vs_ctrl_mean_avg",
            "pos_adv_vs_ctrl_mean_median",
            "pos_adv_vs_ctrl_pos_rounds",
            "pos_adv_vs_ctrl_neg_rounds",
            "neg_adv_vs_ctrl_mean_avg",
            "neg_adv_vs_ctrl_mean_median",
            "pos_adv_vs_neg_p50_avg",
            "pos_adv_vs_neg_p50_median",
            "pos_adv_vs_ctrl_p50_avg",
            "pos_adv_vs_ctrl_p50_median",
        ])
        w.writerow([
            case_name,
            len(rounds),
            avg([r["arms"]["control"]["mean"] for r in rounds]),
            avg([r["arms"]["negative"]["mean"] for r in rounds]),
            avg([r["arms"]["positive"]["mean"] for r in rounds]),
            avg(pos_adv_neg),
            med(pos_adv_neg),
            stddev(pos_adv_neg),
            sum(1 for v in pos_adv_neg if v > 0.0),
            sum(1 for v in pos_adv_neg if v < 0.0),
            avg(pos_adv_ctrl),
            med(pos_adv_ctrl),
            sum(1 for v in pos_adv_ctrl if v > 0.0),
            sum(1 for v in pos_adv_ctrl if v < 0.0),
            avg(neg_adv_ctrl),
            med(neg_adv_ctrl),
            avg(pos_adv_neg_p50),
            med(pos_adv_neg_p50),
            avg(pos_adv_ctrl_p50),
            med(pos_adv_ctrl_p50),
        ])

    with open(out_md, "w", encoding="utf-8") as f:
        f.write(f"# Indirect Alias Follow-up Summary: {case_name or raw_dir.name}\n\n")
        f.write(f"- rounds: {len(rounds)}\n\n")
        f.write("| round | ctrl mean | neg mean | pos mean | pos adv vs neg | pos adv vs ctrl |\n")
        f.write("|---|---:|---:|---:|---:|---:|\n")
        for r in rounds:
            f.write("| {} | {:.3f} | {:.3f} | {:.3f} | {:.3f} | {:.3f} |\n".format(
                r["file"],
                r["arms"]["control"]["mean"],
                r["arms"]["negative"]["mean"],
                r["arms"]["positive"]["mean"],
                r["metrics"].get("pos_adv_vs_neg_mean", 0.0),
                r["metrics"].get("pos_adv_vs_ctrl_mean", 0.0),
            ))
        f.write("\n## Aggregate\n\n")
        f.write(f"- pos advantage vs neg (mean avg/median/std): {avg(pos_adv_neg):.3f} / {med(pos_adv_neg):.3f} / {stddev(pos_adv_neg):.3f}\n")
        f.write(f"- pos advantage vs neg (positive rounds): {sum(1 for v in pos_adv_neg if v > 0.0)}\n")
        f.write(f"- pos advantage vs ctrl (mean avg/median): {avg(pos_adv_ctrl):.3f} / {med(pos_adv_ctrl):.3f}\n")
        f.write(f"- pos advantage vs ctrl (positive rounds): {sum(1 for v in pos_adv_ctrl if v > 0.0)}\n")
        f.write(f"- pos advantage vs neg (p50 avg/median): {avg(pos_adv_neg_p50):.3f} / {med(pos_adv_neg_p50):.3f}\n")
        f.write(f"- pos advantage vs ctrl (p50 avg/median): {avg(pos_adv_ctrl_p50):.3f} / {med(pos_adv_ctrl_p50):.3f}\n")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
