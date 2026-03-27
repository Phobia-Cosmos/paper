#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BOARD="${1:-hotspot-riscv}"
TAG="${2:-branch_icache_current}"
SAMPLES="${3:-80}"
WARMUP="${4:-10}"
TRAIN_REPS="${5:-2048}"
SCENARIO_REPS="${6:-256}"
ROUNDS="${7:-5}"
TIMER="${8:-auto}"

BIN_LOCAL="${ROOT_DIR}/bin/exp_branch_icache_trace_ab"
REMOTE_DIR="/tmp/branch_icache_trace"
REMOTE_BIN="${REMOTE_DIR}/exp_branch_icache_trace_ab"
OUT_DIR="${ROOT_DIR}/results/branch_icache_trace_20260307"
RAW_DIR="${OUT_DIR}/raw/${TAG}"
SUMMARY_DIR="${OUT_DIR}/summary"

mkdir -p "${RAW_DIR}" "${SUMMARY_DIR}"

echo "[+] build local riscv binary"
make -C "${ROOT_DIR}" CC=riscv64-linux-gnu-gcc "${BIN_LOCAL}" >/dev/null

echo "[+] deploy to ${BOARD}:${REMOTE_BIN}"
ssh "${BOARD}" "mkdir -p ${REMOTE_DIR}"
scp -q "${BIN_LOCAL}" "${BOARD}:${REMOTE_BIN}"

echo "[+] run ${ROUNDS} rounds on board (${TAG})"
ssh "${BOARD}" "set -euo pipefail; mod_new=/home/debian/01_board_enablement/c910_board_probe/cache_ops/cache_ops.ko; mod_old=/home/debian/rsb_depth_check_riscv/cache_ops/cache_ops.ko; if [ ! -e /dev/cache_ops ]; then if [ -f \$mod_new ]; then echo debian | sudo -S insmod \$mod_new || true; elif [ -f \$mod_old ]; then echo debian | sudo -S insmod \$mod_old || true; fi; fi; r=1; while [ \$r -le ${ROUNDS} ]; do echo debian | sudo -S taskset -c 0 ${REMOTE_BIN} --csv --timer ${TIMER} ${SAMPLES} ${WARMUP} ${TRAIN_REPS} ${SCENARIO_REPS} > ${REMOTE_DIR}/${TAG}_round\${r}.csv; if [ \$r -eq 1 ]; then echo debian | sudo -S taskset -c 0 ${REMOTE_BIN} --timer ${TIMER} ${SAMPLES} ${WARMUP} ${TRAIN_REPS} ${SCENARIO_REPS} > ${REMOTE_DIR}/${TAG}_pretty.txt; fi; sleep 1; r=\$((r+1)); done"

echo "[+] fetch outputs"
scp -q "${BOARD}:${REMOTE_DIR}/${TAG}_pretty.txt" "${OUT_DIR}/"
for r in $(seq 1 "${ROUNDS}"); do
  scp -q "${BOARD}:${REMOTE_DIR}/${TAG}_round${r}.csv" "${RAW_DIR}/"
done

SUMMARY_CSV="${SUMMARY_DIR}/${TAG}_summary.csv"
SUMMARY_MD="${SUMMARY_DIR}/${TAG}_summary.md"
"${ROOT_DIR}/scripts/summarize_branch_icache_trace.py" "${RAW_DIR}" "${SUMMARY_CSV}" "${SUMMARY_MD}" >/dev/null

echo "[+] done"
echo "    raw: ${RAW_DIR}"
echo "    summary csv: ${SUMMARY_CSV}"
echo "    summary md : ${SUMMARY_MD}"
