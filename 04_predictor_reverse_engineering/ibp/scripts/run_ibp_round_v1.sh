#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_DIR="$ROOT_DIR/bin"
OUT_DIR="$ROOT_DIR/results/ibp_round_$(date +%Y%m%d_%H%M%S)"

mkdir -p "$OUT_DIR"

echo "[+] build reverse experiments"
make -C "$ROOT_DIR" all

if [[ ! -x "$BIN_DIR/exp_ibp_history_v1" ]]; then
  echo "[!] exp_ibp_history_v1 not built. Run this script on RISC-V board." >&2
  exit 1
fi

for hm in 0 1 2; do
  out_t="$OUT_DIR/ibp_target_scan_h${hm}.csv"
  out_s="$OUT_DIR/ibp_site_scan_h${hm}.csv"

  echo "[+] target scan history_mode=$hm -> $out_t"
  taskset -c 0 "$BIN_DIR/exp_ibp_history_v1" 0 "$hm" 1024 64 100 256 > "$out_t"
  python3 "$ROOT_DIR/scripts/analyze_conflicts.py" "$out_t" > "$OUT_DIR/ibp_target_scan_h${hm}_analysis.txt"

  echo "[+] site scan history_mode=$hm -> $out_s"
  taskset -c 0 "$BIN_DIR/exp_ibp_history_v1" 1 "$hm" 1024 64 100 256 > "$out_s"
  python3 "$ROOT_DIR/scripts/analyze_conflicts.py" "$out_s" > "$OUT_DIR/ibp_site_scan_h${hm}_analysis.txt"
done

{
  echo "# IBP Round Results"
  echo
  for hm in 0 1 2; do
    echo "## history_mode=${hm}"
    echo
    echo "### target scan"
    echo '```'
    cat "$OUT_DIR/ibp_target_scan_h${hm}_analysis.txt"
    echo '```'
    echo
    echo "### site scan"
    echo '```'
    cat "$OUT_DIR/ibp_site_scan_h${hm}_analysis.txt"
    echo '```'
    echo
  done
} > "$OUT_DIR/RESULTS.md"

echo "[+] done. output: $OUT_DIR"
