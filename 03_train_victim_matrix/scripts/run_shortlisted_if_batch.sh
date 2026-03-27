#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BOARD="${1:-hotspot-riscv}"
BATCH_TAG="${2:-shortlist_if_batch}"
SAMPLES="${3:-96}"
WARMUP="${4:-12}"
TRAIN_REPS="${5:-2048}"
SCENARIO_REPS="${6:-256}"
ROUNDS="${7:-4}"
TIMER="${8:-auto}"

CASES=(
  train_direct__victim_indirect
  train_conditional__victim_conditional
  train_indirect__victim_conditional
  train_ret__victim_conditional
  train_nonbranch__victim_indirect
)

echo "[+] build local riscv binary exp_full_train_victim_if_matrix"
make -C "${ROOT_DIR}" CC=riscv64-linux-gnu-gcc "${ROOT_DIR}/bin/exp_full_train_victim_if_matrix" >/dev/null
export FULL_IF_MATRIX_SKIP_BUILD=1

for case_name in "${CASES[@]}"; do
  tag="${BATCH_TAG}__${case_name}"
  echo "[+] shortlist case ${case_name}"
  "${ROOT_DIR}/scripts/run_full_if_matrix_case.sh" \
    "${BOARD}" "${case_name}" "${tag}" \
    "${SAMPLES}" "${WARMUP}" "${TRAIN_REPS}" "${SCENARIO_REPS}" "${ROUNDS}" "${TIMER}"
done
