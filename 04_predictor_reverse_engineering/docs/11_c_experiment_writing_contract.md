# C Experiment Writing Contract (from 2026-03-05)

For every new experiment C file in this repo:

1. **File header block must include**
   - experiment goal
   - core hypothesis
   - module-level design
   - main() execution order and why this order is chosen

2. **Key function header comments must include**
   - what microarchitectural state it controls/measures
   - why this function is necessary in the full pipeline
   - what noise/bias it tries to reduce

3. **Output rules**
   - default output: readable sectioned table
   - `--csv` output: machine-friendly stable schema
   - scripts must generate raw + summary(csv) + summary(md)

4. **Measurement rules**
   - always keep warmup phase explicit
   - report both absolute values and normalized metrics/ratios
   - include min/p50/p90/p99 where feasible
