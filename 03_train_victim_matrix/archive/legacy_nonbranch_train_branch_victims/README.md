# Legacy Non-branch Train -> Branch Victim Experiments

This archive keeps the early single-case binaries that were used before the full
matrix runner existed:

- `src/exp_nonbranch_train_victim_direct_if.c`
- `src/exp_nonbranch_train_victim_indirect_if.c`
- `src/exp_nonbranch_train_victim_ret_if.c`
- `scripts/run_nonbranch_train_if_case.sh`

These files are preserved only for traceability with:
- `docs/18_nonbranch_train_branch_victims_results_20260309.md`
- `results/nonbranch_train_branch_victims_20260309/`

They are no longer built by default because `src/exp_full_train_victim_if_matrix.c`
now covers the same train-nonbranch cases inside the unified 5x5 matrix.
