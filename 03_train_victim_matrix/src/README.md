# Train/Victim Source

This stage now contains the maintained train/victim code paths:

- `exp_branch_icache_trace_ab.c`
  - Figure-5A style direct-jump training block A
  - non-branch victim block B
  - mirrored probe target C'

- `nonbranch_train_if_runtime.c`
  - shared runtime for the stage-03 IF experiments

- `exp_full_train_victim_if_matrix.c`
  - one binary for the complete `5 x 5` train/victim IF matrix
  - supports `--list` and `--case train_<x>__victim_<y>`
  - uses the shared runtime and keeps source low-12 bits aligned first

- `exp_pc_relative_mirror_if_matrix.c`
  - strengthened IF screening for PC-relative training semantics
  - only covers `train_direct` / `train_conditional`
  - probes mirrored `C'` instead of reusing the training-side target

- `exp_indirect_alias_followup_if.c`
  - stricter follow-up for the strongest current direction: indirect training
  - compares `A+` vs `A-`:
    - `A+`: indirect train source low-12 VA matches victim source `B`
    - `A-`: indirect train source low-12 VA deliberately mismatches `B`
  - keeps training type, source line offset, and target `C` the same
  - intended to test whether the effect comes from source-address relation
  - current victim coverage:
    - direct
    - indirect
    - nonbranch
    - conditional
    - ret

- `exp_direct_alias_followup_if.c`
  - direct-training follow-up for the mirrored IF path
  - compares three arms for a fixed victim-side mirrored `C'`:
    - `control`: no training
    - `negative`: direct source `A-` with `low12(A-) != low12(B)`
    - `positive`: direct source `A+` with `low12(A+) == low12(B)`
  - keeps:
    - training family = `jal x0, target`
    - source line offset = 60
    - source→target displacement constant across `A+`, `A-`, and `B -> C'`
  - current victim coverage:
    - indirect
    - nonbranch

## Review focus

- `exp_branch_icache_trace_ab.c`
- `nonbranch_train_if_runtime.c`
- `exp_full_train_victim_if_matrix.c`
- `exp_pc_relative_mirror_if_matrix.c`
- `exp_direct_alias_followup_if.c`

Timing and cache-op ABI utilities are shared from stage 02.
Generated assembly stubs are build artifacts and are not meant to be reviewed.

Legacy single-case binaries were moved to:
- `../archive/legacy_nonbranch_train_branch_victims/`
