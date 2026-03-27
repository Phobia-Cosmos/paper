#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_DIR="$ROOT_DIR/bin"
OUT_DIR="$ROOT_DIR/results/btb_round_$(date +%Y%m%d_%H%M%S)"

mkdir -p "$OUT_DIR"

echo "[+] build reverse experiments"
make -C "$ROOT_DIR" all

if [[ ! -x "$BIN_DIR/exp_btb_index_v1" ]]; then
  echo "[!] exp_btb_index_v1 not built. Run this script on RISC-V board." >&2
  exit 1
fi

CFG_LIST=(
  "512 64 80"
  "1024 64 80"
  "2048 128 60"
)

i=0
for cfg in "${CFG_LIST[@]}"; do
  i=$((i + 1))
  read -r train probe samples <<<"$cfg"
  out="$OUT_DIR/btb_index_${i}_t${train}_p${probe}_s${samples}.csv"
  echo "[+] run exp_btb_index_v1 train=$train probe=$probe samples=$samples -> $out"
  taskset -c 0 "$BIN_DIR/exp_btb_index_v1" "$train" "$probe" "$samples" > "$out"
done

SCAN1="$OUT_DIR/btb_index_1_t512_p64_s80.csv"
CAND_FILE="$OUT_DIR/replacement_candidates.txt"

python3 - "$SCAN1" "$CAND_FILE" <<"PY"
import re
import sys
from pathlib import Path

scan = Path(sys.argv[1])
out = Path(sys.argv[2])
text = scan.read_text(encoding="utf-8", errors="ignore").splitlines()

victim = None
rows = []
for line in text:
    if line.startswith("btb stubs="):
        m = re.search(r"victim=(\d+)", line)
        if m:
            victim = int(m.group(1))
    parts = line.strip().split(",")
    if len(parts) == 5 and parts[0].isdigit() and parts[1].startswith("0x"):
        try:
            idx = int(parts[0])
            delta = float(parts[4])
            rows.append((idx, delta))
        except ValueError:
            pass

if victim is None:
    raise SystemExit("cannot parse victim from first scan")

rows.sort(key=lambda x: x[1], reverse=True)
chosen = [idx for idx, _ in rows if idx != victim][:3]
if len(chosen) < 3:
    raise SystemExit("not enough candidates")

out.write_text(
    f"victim={victim}\nA={chosen[0]}\nB={chosen[1]}\nC={chosen[2]}\n",
    encoding="ascii",
)
print(f"victim={victim} A={chosen[0]} B={chosen[1]} C={chosen[2]}")
PY

source "$CAND_FILE"

REP_OUT="$OUT_DIR/btb_replacement_v1.csv"
echo "[+] run exp_btb_replacement_v1 victim=$victim A=$A B=$B C=$C -> $REP_OUT"
taskset -c 0 "$BIN_DIR/exp_btb_replacement_v1" "$victim" "$A" "$B" "$C" 1024 64 120 > "$REP_OUT"

echo "[+] analyze first BTB scan"
python3 "$ROOT_DIR/scripts/analyze_conflicts.py" "$SCAN1" > "$OUT_DIR/btb_index_1_analysis.txt"

cat > "$OUT_DIR/RESULTS.md" <<EOF
# BTB Round Results

## Inputs
- victim/A/B/C: \`$(cat "$CAND_FILE" | tr '\n' ' ')\`
- scan1: \`$SCAN1\`
- replacement: \`$REP_OUT\`

## Analysis
\`\`\`
$(cat "$OUT_DIR/btb_index_1_analysis.txt")
\`\`\`
EOF

echo "[+] done. output: $OUT_DIR"
