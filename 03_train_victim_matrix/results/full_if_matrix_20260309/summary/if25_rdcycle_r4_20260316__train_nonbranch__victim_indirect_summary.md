# Summary: if25_rdcycle_r4_20260316__train_nonbranch__victim_indirect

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
| train_nonbranch__victim_indirect | 4 | 1136323.666667 | 1137267.885417 | -944.218750 | -843.166667 | -944.218750 | 2142.505693 | 1 | 3 | -1516.750000 | -854.500000 | 0/4 | 1.000785 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 24.812500 | 0.000000 | 24.812500 | 23.958333 | 24.812500 | 24.841887 | 2 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 552.687500 | 0.000000 | 552.687500 | 570.083333 | 552.687500 | 116.088304 | 4 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 15877.000000 | 0.000000 | 15877.000000 | 17156.416667 | 15877.000000 | 12814.712378 | 3 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 4569.166667 | 0.000000 | 4569.166667 | 4953.250000 | 4569.166667 | 2100.792081 | 4 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
