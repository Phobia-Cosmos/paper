# Summary: full_if_matrix_rdcycle_r8_20260315__train_conditional__victim_ret

## Meta

- g_sink: `76125232`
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
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-49212`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_ret | 8 | 1138965.981771 | 1137536.976562 | 1429.005208 | 1042.093750 | 1116.375000 | 2346.896225 | 5 | 3 | 1390.000000 | 1591.000000 | 6/2 | 0.998749 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 14.656250 | 11.312500 | 3.343750 | 0.000000 | 8.125000 | 36.535096 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.028589 |
| branches | 8 | 207.604167 | 138.760417 | 68.843750 | 0.000000 | 140.222222 | 470.060584 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.034857 |
| cpu_cycles | 8 | 14676.781250 | 14736.989583 | -60.208333 | -382.666667 | 480.361111 | 22134.662309 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.317090 |
| instructions | 8 | 1845.697917 | 2744.656250 | -898.958334 | 0.000000 | -956.625000 | 5409.176578 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
