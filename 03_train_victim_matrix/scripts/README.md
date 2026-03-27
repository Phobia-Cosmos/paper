# Train/Victim Scripts

This directory owns the run and summary helpers for stage 03.

## Review focus

- `run_branch_icache_trace_current.sh`
- `run_pc_relative_mirror_if_case.sh`
- `run_full_if_matrix_case.sh`
- `run_full_if_matrix_sweep.sh`
- `run_shortlisted_if_batch.sh`
- `run_focus_stability_campaign.sh`
- `run_direct_alias_followup_case.sh`
- `run_indirect_alias_followup_case.sh`
- `summarize_direct_alias_followup.py`
- `summarize_full_if_matrix_sweep.py`
- `summarize_indirect_alias_followup.py`
- `summarize_focus_stability_campaign.py`
- `compare_shortlisted_if_batches.py`
- `summarize_branch_icache_trace.py`
- `compare_branch_icache_trace.py`

The BTB-stub generator is intentionally reused from `../../02_channels_and_primitives/scripts/`.

Legacy single-case runner moved to:
- `../archive/legacy_nonbranch_train_branch_victims/scripts/run_nonbranch_train_if_case.sh`
