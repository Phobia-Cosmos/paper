#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
OUTDIR="$ROOT/results/bht_perfstat_round_$(date +%Y%m%d_%H%M%S)"
PERF_EVENTS='cycles:u,instructions:u,branches:u,branch-misses:u,r1:u,r2:u,r27:u,r7:u,r6:u,r1c:u,r1b:u'

mkdir -p "$OUTDIR"

run_one() {
    name=$1
    shift
    echo "== $name =="
    perf stat -x, -e "$PERF_EVENTS" -- "$@" 2>"$OUTDIR/$name.perf.csv" | tee "$OUTDIR/$name.stdout.txt"
    echo
}

run_one selector64_control "$ROOT/bin/exp_bht_selector_workload_v1" control 64 500 32 64 64
run_one selector64_alias   "$ROOT/bin/exp_bht_selector_workload_v1" alias   64 500 32 64 64
run_one selector128_control "$ROOT/bin/exp_bht_selector_workload_v1" control 128 500 32 64 64
run_one selector128_alias   "$ROOT/bin/exp_bht_selector_workload_v1" alias   128 500 32 64 64
run_one predictor4_control  "$ROOT/bin/exp_bht_predictor_workload_v1" control 4 500 32 64 64 8
run_one predictor4_alias    "$ROOT/bin/exp_bht_predictor_workload_v1" alias   4 500 32 64 64 8

echo "results saved to $OUTDIR"
