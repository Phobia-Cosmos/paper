#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BOARD="${1:-lab-riscv}"
CASE_NAME="${2:-indirect_alias__victim_conditional}"
TAG="${3:-indirect_alias_followup}"
SAMPLES="${4:-48}"
WARMUP="${5:-8}"
TRAIN_REPS="${6:-2048}"
SCENARIO_REPS="${7:-256}"
ROUNDS="${8:-8}"
TIMER="${9:-rdcycle}"

BIN_NAME="exp_indirect_alias_followup_if"
BIN_LOCAL="${ROOT_DIR}/bin/${BIN_NAME}"
REMOTE_DIR="/tmp/indirect_alias_followup_if"
REMOTE_BIN="${REMOTE_DIR}/${BIN_NAME}"
OUT_DIR="${ROOT_DIR}/results/indirect_alias_followup_if_20260315"
RAW_DIR="${OUT_DIR}/raw/${TAG}"
SUMMARY_DIR="${OUT_DIR}/summary"

mkdir -p "${RAW_DIR}" "${SUMMARY_DIR}"

echo "[+] build local riscv binary ${BIN_NAME}"
make -C "${ROOT_DIR}" CC=riscv64-linux-gnu-gcc "${BIN_LOCAL}" >/dev/null

echo "[+] deploy to ${BOARD}:${REMOTE_BIN}"
ssh "${BOARD}" "mkdir -p ${REMOTE_DIR}"
scp -q "${BIN_LOCAL}" "${BOARD}:${REMOTE_BIN}"

echo "[+] run ${ROUNDS} rounds on board (${TAG})"
ssh "${BOARD}" "set -euo pipefail; mod_new=/home/debian/01_board_enablement/c910_board_probe/cache_ops/cache_ops.ko; mod_old=/home/debian/rsb_depth_check_riscv/cache_ops/cache_ops.ko; if [ ! -e /dev/cache_ops ]; then if [ -f \$mod_new ]; then echo debian | sudo -S insmod \$mod_new || true; elif [ -f \$mod_old ]; then echo debian | sudo -S insmod \$mod_old || true; fi; fi; r=1; while [ \$r -le ${ROUNDS} ]; do echo debian | sudo -S taskset -c 0 ${REMOTE_BIN} --case ${CASE_NAME} --csv --timer ${TIMER} ${SAMPLES} ${WARMUP} ${TRAIN_REPS} ${SCENARIO_REPS} > ${REMOTE_DIR}/${TAG}_round\${r}.csv; if [ \$r -eq 1 ]; then echo debian | sudo -S taskset -c 0 ${REMOTE_BIN} --case ${CASE_NAME} --timer ${TIMER} ${SAMPLES} ${WARMUP} ${TRAIN_REPS} ${SCENARIO_REPS} > ${REMOTE_DIR}/${TAG}_pretty.txt; fi; sleep 1; r=\$((r+1)); done"

echo "[+] fetch outputs"
scp -q "${BOARD}:${REMOTE_DIR}/${TAG}_pretty.txt" "${OUT_DIR}/"
for r in $(seq 1 "${ROUNDS}"); do
  scp -q "${BOARD}:${REMOTE_DIR}/${TAG}_round${r}.csv" "${RAW_DIR}/"
done

SUMMARY_CSV="${SUMMARY_DIR}/${TAG}_summary.csv"
SUMMARY_MD="${SUMMARY_DIR}/${TAG}_summary.md"
python3 "${ROOT_DIR}/scripts/summarize_indirect_alias_followup.py" "${RAW_DIR}" "${SUMMARY_CSV}" "${SUMMARY_MD}" >/dev/null

echo "[+] done"
echo "    raw: ${RAW_DIR}"
echo "    summary csv: ${SUMMARY_CSV}"
echo "    summary md : ${SUMMARY_MD}"
