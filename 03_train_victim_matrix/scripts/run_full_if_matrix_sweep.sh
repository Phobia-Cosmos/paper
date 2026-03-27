#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BOARD="${1:-hotspot-riscv}"
SWEEP_TAG="${2:-full_if_matrix_screen_20260309}"
SAMPLES="${3:-24}"
WARMUP="${4:-6}"
TRAIN_REPS="${5:-1024}"
SCENARIO_REPS="${6:-128}"
ROUNDS="${7:-2}"
TIMER="${8:-auto}"

OUT_DIR="${ROOT_DIR}/results/full_if_matrix_20260309"
SUMMARY_DIR="${OUT_DIR}/summary"
mkdir -p "${SUMMARY_DIR}"

TRAINS=(nonbranch direct indirect conditional ret)
VICTIMS=(nonbranch direct indirect conditional ret)

echo "[+] build local riscv binary exp_full_train_victim_if_matrix"
make -C "${ROOT_DIR}" CC=riscv64-linux-gnu-gcc "${ROOT_DIR}/bin/exp_full_train_victim_if_matrix" >/dev/null
export FULL_IF_MATRIX_SKIP_BUILD=1

for train in "${TRAINS[@]}"; do
  for victim in "${VICTIMS[@]}"; do
    case_name="train_${train}__victim_${victim}"
    tag="${SWEEP_TAG}__${case_name}"
    echo "[+] case ${case_name}"
    "${ROOT_DIR}/scripts/run_full_if_matrix_case.sh" \
      "${BOARD}" "${case_name}" "${tag}" \
      "${SAMPLES}" "${WARMUP}" "${TRAIN_REPS}" "${SCENARIO_REPS}" "${ROUNDS}" "${TIMER}"
  done
done

SWEEP_SUMMARY_CSV="${SUMMARY_DIR}/${SWEEP_TAG}_summary.csv"
SWEEP_SUMMARY_MD="${SUMMARY_DIR}/${SWEEP_TAG}_summary.md"
python3 "${ROOT_DIR}/scripts/summarize_full_if_matrix_sweep.py" \
  "${SUMMARY_DIR}" "${SWEEP_SUMMARY_CSV}" "${SWEEP_SUMMARY_MD}" "${SWEEP_TAG}__"

echo "[+] sweep summary csv: ${SWEEP_SUMMARY_CSV}"
echo "[+] sweep summary md : ${SWEEP_SUMMARY_MD}"
