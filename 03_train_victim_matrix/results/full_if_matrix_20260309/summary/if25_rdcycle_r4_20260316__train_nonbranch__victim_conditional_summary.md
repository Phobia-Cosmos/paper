# Summary: if25_rdcycle_r4_20260316__train_nonbranch__victim_conditional

## Meta

- g_sink: `303084592`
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
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `8`
- warmup: `8`

## Address Layout

- probe_target: `0x21044`
- train_source: `0x1303c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_conditional | 4 | 1133774.614583 | 1135470.109375 | -1695.494792 | -2814.302083 | -1695.494792 | 3166.274549 | 1 | 3 | -177.750000 | -344.000000 | 2/2 | 1.001473 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 12.000000 | 16.583333 | -4.583333 | 0.000000 | -4.583333 | 40.681947 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 370.458333 | 199.979167 | 170.479167 | 0.000000 | 170.479167 | 824.536857 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 13051.958333 | 19852.645833 | -6800.687500 | -13548.625000 | -6800.687500 | 38767.274412 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 3275.854167 | 1518.458333 | 1757.395833 | 0.000000 | 1757.395833 | 7004.234777 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
