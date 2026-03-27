# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_conditional__victim_conditional

## Meta

- g_sink: `359794784`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `Probe mirrored C' at victim-relative displacement matching training C; A->C=4036 bytes, B->C'=4036 bytes`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is taken `beq zero, zero, C`; probe mirrored C' at the same PC-relative displacement from B`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source B is taken `beq zero, zero, arch_target`; architectural target is distinct from mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `64`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x1d000`
- train_source: `0x1403c`
- victim_arch_target: `0x1c07c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_conditional | 8 | 1157515.869792 | 1158960.260417 | -1444.390625 | 75.593750 | -1056.243056 | 3399.374670 | 5 | 3 | -1424.625000 | -594.500000 | 3/5 | 1.001314 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 3.052083 | 21.489583 | -18.437500 | -11.916666 | -14.152778 | 20.583913 | 0 | 5 | 0.000000 | 0.000000 | 0/0 | 0.163823 |
| branches | 8 | 181.114583 | 353.687500 | -172.572917 | 0.000000 | -107.569444 | 258.604869 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.772480 |
| cpu_cycles | 8 | 7427.885417 | 12930.635417 | -5502.750000 | 0.000000 | -3446.430556 | 11887.267249 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.208055 |
| instructions | 8 | 1647.250000 | 3151.541667 | -1504.291667 | 0.000000 | -1012.902778 | 2476.919601 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.234464 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
