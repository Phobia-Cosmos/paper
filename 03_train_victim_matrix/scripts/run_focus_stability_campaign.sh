#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BOARD="${1:-lab-riscv}"
CAMPAIGN_TAG="${2:-focus_stability_20260313}"
SAMPLES="${3:-48}"
WARMUP="${4:-8}"
TRAIN_REPS="${5:-2048}"
SCENARIO_REPS="${6:-256}"
ROUNDS="${7:-8}"
BATCHES="${8:-5}"
TIMER="${9:-auto}"

SUMMARY_DIR="${ROOT_DIR}/results/full_if_matrix_20260309/summary"
mkdir -p "${SUMMARY_DIR}"

CASES=(
  train_direct__victim_conditional
  train_nonbranch__victim_direct
  train_nonbranch__victim_ret
  train_direct__victim_direct
  train_direct__victim_indirect
  train_nonbranch__victim_indirect
  train_ret__victim_conditional
  train_nonbranch__victim_conditional
)

echo "[+] build local riscv binary exp_full_train_victim_if_matrix"
make -C "${ROOT_DIR}" CC=riscv64-linux-gnu-gcc "${ROOT_DIR}/bin/exp_full_train_victim_if_matrix" >/dev/null
export FULL_IF_MATRIX_SKIP_BUILD=1

for b in $(seq 1 "${BATCHES}"); do
  batch_tag="${CAMPAIGN_TAG}_b${b}"
  echo "[+] batch ${b}/${BATCHES}: ${batch_tag}"
  for case_name in "${CASES[@]}"; do
    tag="${batch_tag}__${case_name}"
    echo "[+] case ${case_name}"
    "${ROOT_DIR}/scripts/run_full_if_matrix_case.sh" \
      "${BOARD}" "${case_name}" "${tag}" \
      "${SAMPLES}" "${WARMUP}" "${TRAIN_REPS}" "${SCENARIO_REPS}" "${ROUNDS}" "${TIMER}"
  done

  python3 "${ROOT_DIR}/scripts/summarize_full_if_matrix_sweep.py" \
    "${SUMMARY_DIR}" \
    "${SUMMARY_DIR}/${batch_tag}_summary.csv" \
    "${SUMMARY_DIR}/${batch_tag}_summary.md" \
    "${batch_tag}__"
done

python3 "${ROOT_DIR}/scripts/summarize_focus_stability_campaign.py" \
  "${SUMMARY_DIR}" \
  "${SUMMARY_DIR}/${CAMPAIGN_TAG}_campaign_summary.csv" \
  "${SUMMARY_DIR}/${CAMPAIGN_TAG}_campaign_summary.md" \
  "${CAMPAIGN_TAG}_b"

echo "[+] campaign summary csv: ${SUMMARY_DIR}/${CAMPAIGN_TAG}_campaign_summary.csv"
echo "[+] campaign summary md : ${SUMMARY_DIR}/${CAMPAIGN_TAG}_campaign_summary.md"
