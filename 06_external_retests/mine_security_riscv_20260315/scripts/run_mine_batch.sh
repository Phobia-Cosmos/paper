set -e
ROOT=/home/debian/Mine-security-riscv-main-rerun
OUT=/home/debian/mine_rerun_results_20260315
rm -rf "$OUT"
mkdir -p "$OUT"
run_exp(){
  name="$1"; shift
  dir="$1"; shift
  cmd="$*"
  {
    echo "[NAME] $name"
    echo "[DIR] $dir"
    echo "[CMD] $cmd"
    echo "[BEGIN] $(date -Iseconds)"
    cd "$ROOT/$dir"
    eval "$cmd"
    rc=$?
    echo "[RC] $rc"
    echo "[END] $(date -Iseconds)"
  } > "$OUT/${name}.log" 2>&1 || true
}
run_exp access_retired access-retired 'make clean && make && make prepare && timeout 20s ./main'
run_exp evict_reload_histogram evict_reload_histogram 'make clean && make && timeout 20s ./hist-c906'
run_exp fence_flush fence-flush 'make clean && make && timeout 20s ./hist'
run_exp fgprime_probe_histogram fgprime_probe_histogram 'make clean && make && timeout 20s ./hist'
run_exp flush_fault flush-fault 'make clean && make && timeout 20s ./flush-fault && python3 stats.py flush-fault && timeout 20s ./flush-ret && python3 stats.py flush-ret'
run_exp flush_flush_histogram flush_flush_histogram 'make clean && make && timeout 20s ./hist'
run_exp flush_reload_histogram flush_reload_histogram 'make clean && make && timeout 20s ./hist'
run_exp iflush_reload_histogram iflush_reload_histogram 'make clean && make && timeout 20s ./hist'
run_exp inst_cycles inst-cycles 'make clean && make && timeout 20s ./main'
run_exp interrupt_timing interrupt-timing 'make clean && make && timeout 10s ./attacker'
run_exp page_walk page-walk 'make clean && make && timeout 20s ./main && timeout 20s ./test'
run_exp prime_probe_histogram prime_probe_histogram 'make clean && make && timeout 20s ./hist-c906'
run_exp spectre spectre 'make clean && make && timeout 60s ./spectre'
run_exp spectre_v1 spectre-v1 'make clean && make && timeout 20s ./hist'
run_exp square_multiply square-multiply 'make clean && make && timeout 20s ./main'
run_exp timer_drift timer-drift 'make clean && make && timeout 8s ./main'
run_exp timer_evaluation timer-evaluation 'make clean && make && timeout 20s ./main && timeout 20s ./timer-resolution'
run_exp tlb_evict_histogram tlb_evict_histogram 'make clean && make && timeout 20s ./hist'
run_exp zigzagger zigzagger 'make clean && make && timeout 20s ./main'
# classify skipped ones
for f in aes_example mbedtls-key-leak m-mode-instr-count; do
  {
    echo "[NAME] $f"
    echo "[STATUS] skipped"
    echo "[REASON] external dependency / kernel-module / second-machine workflow"
  } > "$OUT/${f}.log"
done
printf 'done\n'
ls -1 "$OUT" | sort
