#!/usr/bin/env python3
import csv
import glob
import sys
from pathlib import Path
from statistics import median


def load_batch(summary_dir: Path, prefix: str):
    rows = {}
    for fp in sorted(glob.glob(str(summary_dir / f"{prefix}__*_summary.csv"))):
        name = Path(fp).name
        case = name[len(prefix) + 2 : -len("_summary.csv")]
        with open(fp, "r", encoding="utf-8") as f:
            for row in csv.DictReader(f):
                rows[case] = {
                    "summary_csv": name,
                    "count": row["count"],
                    "control_mean": row["control_mean_avg"],
                    "attack_mean": row["attack_mean_avg"],
                    "delta": row["delta_avg"],
                    "delta_median": row.get("delta_median", row["delta_avg"]),
                    "delta_trimmed_mean": row.get("delta_trimmed_mean", row["delta_avg"]),
                    "delta_stddev": row.get("delta_stddev", "0"),
                    "delta_pos_rounds": row.get("delta_pos_rounds", "0"),
                    "delta_neg_rounds": row.get("delta_neg_rounds", "0"),
                    "ratio": row["ratio_avg"],
                    "control_p50": row["control_p50_avg"],
                    "attack_p50": row["attack_p50_avg"],
                    "control_p90": row["control_p90_avg"],
                    "attack_p90": row["attack_p90_avg"],
                }
                break
    return rows


def load_round_medians(raw_root: Path, prefix: str, case: str):
    raw_dir = raw_root / f"{prefix}__{case}"
    mean_deltas = []
    p50_deltas = []
    p90_deltas = []

    for fp in sorted(glob.glob(str(raw_dir / "*.csv"))):
        with open(fp, "r", encoding="utf-8") as f:
            for row in csv.reader(f):
                if len(row) >= 10 and row[0] == "case" and row[1].startswith("train_"):
                    mean_deltas.append(float(row[4]))
                    p50_deltas.append(float(row[6]) - float(row[7]))
                    p90_deltas.append(float(row[8]) - float(row[9]))
                    break

    if not mean_deltas:
        return None

    return {
        "round_median_delta": median(mean_deltas),
        "round_median_p50_delta": median(p50_deltas),
        "round_median_p90_delta": median(p90_deltas),
    }


def main() -> int:
    if len(sys.argv) != 6:
        print(
            "usage: compare_shortlisted_if_batches.py <summary_dir> <on_prefix> <off_prefix> <out_csv> <out_md>",
            file=sys.stderr,
        )
        return 1

    summary_dir = Path(sys.argv[1])
    raw_root = summary_dir.parent / "raw"
    on_prefix = sys.argv[2]
    off_prefix = sys.argv[3]
    out_csv = Path(sys.argv[4])
    out_md = Path(sys.argv[5])

    on_rows = load_batch(summary_dir, on_prefix)
    off_rows = load_batch(summary_dir, off_prefix)
    cases = sorted(set(on_rows) | set(off_rows))

    out_csv.parent.mkdir(parents=True, exist_ok=True)
    out_md.parent.mkdir(parents=True, exist_ok=True)

    with open(out_csv, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(
            [
                "case",
                "on_delta",
                "off_delta",
                "delta_shift_off_minus_on",
                "on_delta_median",
                "off_delta_median",
                "delta_median_shift_off_minus_on",
                "on_delta_trimmed",
                "off_delta_trimmed",
                "delta_trimmed_shift_off_minus_on",
                "on_ratio",
                "off_ratio",
                "on_delta_stddev",
                "off_delta_stddev",
                "on_pos_rounds",
                "off_pos_rounds",
                "on_neg_rounds",
                "off_neg_rounds",
                "on_round_median_delta",
                "off_round_median_delta",
                "on_p50_delta",
                "off_p50_delta",
                "on_p90_delta",
                "off_p90_delta",
                "on_round_median_p50_delta",
                "off_round_median_p50_delta",
                "on_round_median_p90_delta",
                "off_round_median_p90_delta",
                "on_summary_csv",
                "off_summary_csv",
            ]
        )
        for case in cases:
            on = on_rows.get(case)
            off = off_rows.get(case)
            on_rounds = load_round_medians(raw_root, on_prefix, case)
            off_rounds = load_round_medians(raw_root, off_prefix, case)
            on_delta = float(on["delta"]) if on else float("nan")
            off_delta = float(off["delta"]) if off else float("nan")
            on_delta_median = float(on["delta_median"]) if on else float("nan")
            off_delta_median = float(off["delta_median"]) if off else float("nan")
            on_delta_trimmed = float(on["delta_trimmed_mean"]) if on else float("nan")
            off_delta_trimmed = float(off["delta_trimmed_mean"]) if off else float("nan")
            on_p50_delta = (
                float(on["control_p50"]) - float(on["attack_p50"]) if on else float("nan")
            )
            off_p50_delta = (
                float(off["control_p50"]) - float(off["attack_p50"]) if off else float("nan")
            )
            on_p90_delta = (
                float(on["control_p90"]) - float(on["attack_p90"]) if on else float("nan")
            )
            off_p90_delta = (
                float(off["control_p90"]) - float(off["attack_p90"]) if off else float("nan")
            )
            w.writerow(
                [
                    case,
                    on["delta"] if on else "NA",
                    off["delta"] if off else "NA",
                    f"{off_delta - on_delta:.6f}" if on and off else "NA",
                    on["delta_median"] if on else "NA",
                    off["delta_median"] if off else "NA",
                    f"{off_delta_median - on_delta_median:.6f}" if on and off else "NA",
                    on["delta_trimmed_mean"] if on else "NA",
                    off["delta_trimmed_mean"] if off else "NA",
                    f"{off_delta_trimmed - on_delta_trimmed:.6f}" if on and off else "NA",
                    on["ratio"] if on else "NA",
                    off["ratio"] if off else "NA",
                    on["delta_stddev"] if on else "NA",
                    off["delta_stddev"] if off else "NA",
                    on["delta_pos_rounds"] if on else "NA",
                    off["delta_pos_rounds"] if off else "NA",
                    on["delta_neg_rounds"] if on else "NA",
                    off["delta_neg_rounds"] if off else "NA",
                    f"{on_rounds['round_median_delta']:.6f}" if on_rounds else "NA",
                    f"{off_rounds['round_median_delta']:.6f}" if off_rounds else "NA",
                    f"{on_p50_delta:.6f}" if on else "NA",
                    f"{off_p50_delta:.6f}" if off else "NA",
                    f"{on_p90_delta:.6f}" if on else "NA",
                    f"{off_p90_delta:.6f}" if off else "NA",
                    f"{on_rounds['round_median_p50_delta']:.6f}" if on_rounds else "NA",
                    f"{off_rounds['round_median_p50_delta']:.6f}" if off_rounds else "NA",
                    f"{on_rounds['round_median_p90_delta']:.6f}" if on_rounds else "NA",
                    f"{off_rounds['round_median_p90_delta']:.6f}" if off_rounds else "NA",
                    on["summary_csv"] if on else "NA",
                    off["summary_csv"] if off else "NA",
                ]
            )

    with open(out_md, "w", encoding="utf-8") as f:
        f.write("# Shortlisted IF Batch Compare\n\n")
        f.write(f"- on prefix : `{on_prefix}`\n")
        f.write(f"- off prefix: `{off_prefix}`\n")
        f.write(f"- summary dir: `{summary_dir}`\n\n")
        f.write(
            "| case | on mean | off mean | mean shift | on median | off median | median shift | on trim | off trim | trim shift | on ratio | off ratio | on std | off std | on pos | off pos | on neg | off neg | on round-med delta | off round-med delta | on p50 delta | off p50 delta | on p90 delta | off p90 delta | on round-med p50 | off round-med p50 | on round-med p90 | off round-med p90 |\n"
        )
        f.write("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n")
        for case in cases:
            on = on_rows.get(case)
            off = off_rows.get(case)
            on_rounds = load_round_medians(raw_root, on_prefix, case)
            off_rounds = load_round_medians(raw_root, off_prefix, case)
            on_delta = float(on["delta"]) if on else float("nan")
            off_delta = float(off["delta"]) if off else float("nan")
            on_delta_median = float(on["delta_median"]) if on else float("nan")
            off_delta_median = float(off["delta_median"]) if off else float("nan")
            on_delta_trimmed = float(on["delta_trimmed_mean"]) if on else float("nan")
            off_delta_trimmed = float(off["delta_trimmed_mean"]) if off else float("nan")
            on_p50_delta = (
                float(on["control_p50"]) - float(on["attack_p50"]) if on else float("nan")
            )
            off_p50_delta = (
                float(off["control_p50"]) - float(off["attack_p50"]) if off else float("nan")
            )
            on_p90_delta = (
                float(on["control_p90"]) - float(on["attack_p90"]) if on else float("nan")
            )
            off_p90_delta = (
                float(off["control_p90"]) - float(off["attack_p90"]) if off else float("nan")
            )
            f.write(
                "| {} | {} | {} | {} | {} | {} | {} | {} | {} | {} | {} | {} | {} | {} | {} | {} |\n".format(
                    case,
                    on["delta"] if on else "NA",
                    off["delta"] if off else "NA",
                    f"{off_delta - on_delta:.6f}" if on and off else "NA",
                    on["delta_median"] if on else "NA",
                    off["delta_median"] if off else "NA",
                    f"{off_delta_median - on_delta_median:.6f}" if on and off else "NA",
                    on["delta_trimmed_mean"] if on else "NA",
                    off["delta_trimmed_mean"] if off else "NA",
                    f"{off_delta_trimmed - on_delta_trimmed:.6f}" if on and off else "NA",
                    on["ratio"] if on else "NA",
                    off["ratio"] if off else "NA",
                    on["delta_stddev"] if on else "NA",
                    off["delta_stddev"] if off else "NA",
                    on["delta_pos_rounds"] if on else "NA",
                    off["delta_pos_rounds"] if off else "NA",
                    on["delta_neg_rounds"] if on else "NA",
                    off["delta_neg_rounds"] if off else "NA",
                    f"{on_rounds['round_median_delta']:.6f}" if on_rounds else "NA",
                    f"{off_rounds['round_median_delta']:.6f}" if off_rounds else "NA",
                    f"{on_p50_delta:.6f}" if on else "NA",
                    f"{off_p50_delta:.6f}" if off else "NA",
                    f"{on_p90_delta:.6f}" if on else "NA",
                    f"{off_p90_delta:.6f}" if off else "NA",
                    f"{on_rounds['round_median_p50_delta']:.6f}" if on_rounds else "NA",
                    f"{off_rounds['round_median_p50_delta']:.6f}" if off_rounds else "NA",
                    f"{on_rounds['round_median_p90_delta']:.6f}" if on_rounds else "NA",
                    f"{off_rounds['round_median_p90_delta']:.6f}" if off_rounds else "NA",
                )
            )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
