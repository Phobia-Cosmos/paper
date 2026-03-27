#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
OUTDIR="$ROOT/results/bht_perf_round_$(date +%Y%m%d_%H%M%S)"

mkdir -p "$OUTDIR"

echo "== selector perf step 64 =="
"$ROOT/bin/exp_bht_selector_perf_v1" 64 80 32 64 64 | tee "$OUTDIR/selector_perf_step64.txt"
echo
echo "== selector perf step 128 =="
"$ROOT/bin/exp_bht_selector_perf_v1" 128 80 32 64 64 | tee "$OUTDIR/selector_perf_step128.txt"
echo
echo "== predictor perf step 4 =="
"$ROOT/bin/exp_bht_predictor_perf_v1" 4 80 32 64 64 8 | tee "$OUTDIR/predictor_perf_step4.txt"

echo
echo "results saved to $OUTDIR"
