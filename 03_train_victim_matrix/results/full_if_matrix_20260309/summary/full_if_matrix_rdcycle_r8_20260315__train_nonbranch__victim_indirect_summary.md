# Summary: full_if_matrix_rdcycle_r8_20260315__train_nonbranch__victim_indirect

## Meta

- g_sink: `245232688`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With non-branch training, probe victim fall-through after the source instruction`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a non-branch at line offset 60; prediction hypothesis is straight-line fetch`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `4`
- warmup: `8`

## Address Layout

- probe_target: `0x1f040`
- train_source: `0x1303c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_indirect | 8 | 1139863.479167 | 1139307.442708 | 556.036458 | 830.427083 | 361.597222 | 1805.405990 | 5 | 3 | 1568.125000 | 426.500000 | 6/2 | 0.999514 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 27.468750 | 0.000000 | 27.468750 | 0.000000 | 21.888889 | 37.348837 | 3 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 388.041667 | 168.322917 | 219.718750 | 341.500000 | 252.805556 | 609.417701 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 22299.666667 | 10262.729167 | 12036.937500 | 25094.333333 | 16591.875000 | 32201.554078 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 5074.062500 | 1676.458333 | 3397.604167 | 6501.041667 | 4370.236111 | 5852.451391 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
