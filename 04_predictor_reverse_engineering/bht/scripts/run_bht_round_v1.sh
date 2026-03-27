#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
OUTDIR="$ROOT/results/bht_round_$(date +%Y%m%d_%H%M%S)"

mkdir -p "$OUTDIR"

echo "== selector step 64 =="
"$ROOT/bin/exp_bht_selector_alias_v1" 64 500 32 64 64 | tee "$OUTDIR/selector_step64.txt"
echo
echo "== selector step 128 =="
"$ROOT/bin/exp_bht_selector_alias_v1" 128 500 32 64 64 | tee "$OUTDIR/selector_step128.txt"
echo
echo "== predictor alias step 4 =="
"$ROOT/bin/exp_bht_predictor_fixedghr_v1" 4 500 32 64 64 8 | tee "$OUTDIR/predictor_step4.txt"

echo
echo "results saved to $OUTDIR"
