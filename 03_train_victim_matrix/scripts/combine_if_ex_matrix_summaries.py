#!/usr/bin/env python3
import csv
import sys
from pathlib import Path

ORDER = ["nonbranch", "direct", "indirect", "conditional", "ret"]


def load_summary(path: Path):
    data = {}
    with path.open("r", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            case = row.get("case", "")
            if not case.startswith("train_"):
                continue
            data[case] = row
    return data


def case_key(case: str):
    try:
        left, right = case.split("__victim_")
        train = left[len("train_"):]
        victim = right
        return (ORDER.index(train), ORDER.index(victim), case)
    except Exception:
        return (999, 999, case)


def getv(row, key, default=""):
    return row.get(key, default) if row else default


def classify(row):
    if not row:
        return "missing"
    try:
        delta = float(row.get("delta_mean_control_minus_attack", "0") or 0)
        pos = int(float(row.get("delta_pos_rounds", "0") or 0))
        neg = int(float(row.get("delta_neg_rounds", "0") or 0))
    except Exception:
        return "invalid"
    if delta > 0 and pos > neg:
        return "positive"
    if delta < 0 and neg > pos:
        return "negative"
    return "mixed"


def main() -> int:
    if len(sys.argv) != 5:
        print("usage: combine_if_ex_matrix_summaries.py <if_summary_csv> <ex_summary_csv> <out_csv> <out_md>", file=sys.stderr)
        return 1

    if_csv = Path(sys.argv[1])
    ex_csv = Path(sys.argv[2])
    out_csv = Path(sys.argv[3])
    out_md = Path(sys.argv[4])

    if_data = load_summary(if_csv)
    ex_data = load_summary(ex_csv)
    all_cases = sorted(set(if_data) | set(ex_data), key=case_key)

    out_csv.parent.mkdir(parents=True, exist_ok=True)
    out_md.parent.mkdir(parents=True, exist_ok=True)

    with out_csv.open("w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow([
            "case",
            "if_delta_mean", "if_delta_median", "if_pos_rounds", "if_neg_rounds", "if_ratio", "if_class",
            "ex_delta_mean", "ex_delta_median", "ex_pos_rounds", "ex_neg_rounds", "ex_ratio", "ex_class",
        ])
        for case in all_cases:
            ir = if_data.get(case)
            er = ex_data.get(case)
            w.writerow([
                case,
                getv(ir, "delta_mean_control_minus_attack"),
                getv(ir, "delta_median_control_minus_attack"),
                getv(ir, "delta_pos_rounds"),
                getv(ir, "delta_neg_rounds"),
                getv(ir, "ratio_mean_attack_over_control"),
                classify(ir),
                getv(er, "delta_mean_control_minus_attack"),
                getv(er, "delta_median_control_minus_attack"),
                getv(er, "delta_pos_rounds"),
                getv(er, "delta_neg_rounds"),
                getv(er, "ratio_mean_attack_over_control"),
                classify(er),
            ])

    with out_md.open("w", encoding="utf-8") as f:
        f.write("# IF / EX 25-case combined summary\n\n")
        f.write(f"- IF summary: `{if_csv}`\n")
        f.write(f"- EX summary: `{ex_csv}`\n\n")
        f.write("| case | IF Δmean(c-a) | IF Δmedian | IF p/n | IF class | EX Δmean(c-a) | EX Δmedian | EX p/n | EX class |\n")
        f.write("|---|---:|---:|---:|---|---:|---:|---:|---|\n")
        for case in all_cases:
            ir = if_data.get(case)
            er = ex_data.get(case)
            f.write(
                "| {} | {} | {} | {}/{} | {} | {} | {} | {}/{} | {} |\n".format(
                    case,
                    getv(ir, "delta_mean_control_minus_attack", "-"),
                    getv(ir, "delta_median_control_minus_attack", "-"),
                    getv(ir, "delta_pos_rounds", "-"),
                    getv(ir, "delta_neg_rounds", "-"),
                    classify(ir),
                    getv(er, "delta_mean_control_minus_attack", "-"),
                    getv(er, "delta_median_control_minus_attack", "-"),
                    getv(er, "delta_pos_rounds", "-"),
                    getv(er, "delta_neg_rounds", "-"),
                    classify(er),
                )
            )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
