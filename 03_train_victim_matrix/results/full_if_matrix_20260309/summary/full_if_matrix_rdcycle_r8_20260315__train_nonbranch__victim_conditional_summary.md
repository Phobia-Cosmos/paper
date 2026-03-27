# Summary: full_if_matrix_rdcycle_r8_20260315__train_nonbranch__victim_conditional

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
| train_nonbranch__victim_conditional | 8 | 1128648.408854 | 1129024.721354 | -376.312500 | -833.791667 | -724.395834 | 2766.050456 | 4 | 4 | -100.125000 | 108.000000 | 5/3 | 1.000373 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 24.114583 | 9.677083 | 14.437500 | 0.000000 | 16.375000 | 47.608589 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 308.302083 | 272.927083 | 35.375000 | 244.041666 | 70.222222 | 626.189246 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 18850.187500 | 17358.406250 | 1491.781250 | 796.166666 | 2754.513889 | 38027.718704 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 3688.614583 | 3448.333334 | 240.281250 | -463.541667 | -336.847223 | 7316.096246 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
