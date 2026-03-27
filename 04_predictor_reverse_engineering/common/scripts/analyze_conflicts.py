#!/usr/bin/env python3
import argparse
import statistics
from pathlib import Path


def load_rows(path: Path):
    rows = []
    started = False

    for raw in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        line = raw.strip()
        if not line:
            continue
        if line.startswith("Top alias"):
            break
        if line.startswith("idx,"):
            started = True
            continue
        if not started:
            continue

        parts = line.split(",")
        if len(parts) != 5:
            continue
        if not parts[0].isdigit():
            continue
        if not parts[1].startswith("0x"):
            continue

        try:
            idx = int(parts[0], 10)
            delta = float(parts[4])
        except ValueError:
            continue

        rows.append((idx, delta))

    return rows


def score_period(rows, p, z_th):
    vals = [d for _, d in rows]
    mu = statistics.mean(vals)
    sigma = statistics.pstdev(vals) if len(vals) > 1 else 0.0
    th = mu + z_th * sigma
    hot = [i for i, d in rows if d > th]

    buckets = {}
    for i in hot:
        r = i % p
        buckets[r] = buckets.get(r, 0) + 1

    if not buckets:
        return 0, None, 0, len(hot), mu, sigma

    best_residue, best_count = max(buckets.items(), key=lambda x: x[1])
    return best_count, best_residue, len(buckets), len(hot), mu, sigma


def main():
    ap = argparse.ArgumentParser(description="Analyze conflict scan CSV (BTB/IBP)")
    ap.add_argument("csv", type=Path)
    ap.add_argument("--top", type=int, default=20)
    ap.add_argument("--p-min", type=int, default=8)
    ap.add_argument("--p-max", type=int, default=1024)
    ap.add_argument("--z", type=float, default=2.5)
    args = ap.parse_args()

    rows = load_rows(args.csv)
    if not rows:
        raise SystemExit("no rows parsed")

    rows_sorted = sorted(rows, key=lambda x: x[1], reverse=True)
    vals = [d for _, d in rows]
    mu = statistics.mean(vals)
    sigma = statistics.pstdev(vals) if len(vals) > 1 else 0.0

    print(f"file={args.csv}")
    print(f"rows={len(rows)} mean={mu:.6f} std={sigma:.6f}")
    print(f"top{args.top}:")
    for i, d in rows_sorted[: args.top]:
        z = (d - mu) / sigma if sigma > 0 else 0.0
        print(f"  idx={i:5d} delta={d: .6f} z={z: .2f}")

    best = None
    for p in range(args.p_min, args.p_max + 1):
        best_count, residue, unique_res, hot_cnt, _, _ = score_period(rows, p, args.z)
        score = (best_count, -unique_res, hot_cnt)
        if best is None or score > best[0]:
            best = (score, p, residue, best_count, unique_res, hot_cnt)

    if best is not None:
        _, p, residue, best_count, unique_res, hot_cnt = best
        print("period_scan_best:")
        print(
            f"  p={p} best_residue={residue} residue_hits={best_count} unique_hot_residues={unique_res} hot_total={hot_cnt}"
        )


if __name__ == "__main__":
    main()
