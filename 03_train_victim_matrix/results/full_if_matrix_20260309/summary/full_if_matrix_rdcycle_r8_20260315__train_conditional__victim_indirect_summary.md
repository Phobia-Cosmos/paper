# Summary: full_if_matrix_rdcycle_r8_20260315__train_conditional__victim_indirect

## Meta

- g_sink: `43602992`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; probe the training conditional target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-32828`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_indirect | 8 | 1143303.291667 | 1145657.875000 | -2354.583333 | -239.781250 | -331.815972 | 6183.137677 | 4 | 4 | -2568.875000 | -1025.000000 | 2/6 | 1.002074 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 20.375000 | 22.979167 | -2.604167 | 0.000000 | -2.263889 | 32.920958 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.266020 |
| branches | 8 | 248.593750 | 313.343750 | -64.750000 | 0.000000 | -59.333333 | 395.036191 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.259564 |
| cpu_cycles | 8 | 11811.520833 | 22592.770833 | -10781.250000 | -7258.250000 | -8070.444444 | 21376.124421 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.824412 |
| instructions | 8 | 2939.385417 | 5303.864583 | -2364.479167 | -972.541667 | -1742.250000 | 4944.559461 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.785207 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
