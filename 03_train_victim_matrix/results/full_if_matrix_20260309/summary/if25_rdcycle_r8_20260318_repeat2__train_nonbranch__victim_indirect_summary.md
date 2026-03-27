# Summary: if25_rdcycle_r8_20260318_repeat2__train_nonbranch__victim_indirect

## Meta

- g_sink: `332727344`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With non-branch training, probe victim fall-through after the source instruction`
- samples: `64`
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
- warmup: `12`

## Address Layout

- probe_target: `0x1f040`
- train_source: `0x1303c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_indirect | 8 | 1127779.605469 | 1126812.521484 | 967.083984 | 671.585938 | 729.510417 | 852.589045 | 8 | 0 | 938.250000 | 1118.500000 | 5/3 | 0.999156 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 30.604167 | 15.000000 | 15.604167 | 25.000000 | 17.597222 | 40.009911 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.410475 |
| branches | 8 | 386.500000 | 232.093750 | 154.406250 | 368.041667 | 150.152778 | 578.222297 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.435415 |
| cpu_cycles | 8 | 22778.572917 | 9060.833333 | 13717.739583 | 23960.833333 | 13877.125000 | 31106.827740 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 4940.572917 | 2116.864583 | 2823.708333 | 4034.333333 | 2675.111111 | 6788.973923 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.610170 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
