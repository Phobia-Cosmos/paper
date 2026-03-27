# Summary: direct_candidates_mhintoff_20260317__train_direct__victim_conditional

## Meta

- g_sink: `28545072`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-49212`
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_conditional | 6 | 1121563.127604 | 1118580.302083 | 2982.825521 | 1362.679688 | 1640.429688 | 4321.255855 | 5 | 1 | 2075.833333 | 1200.000000 | 4/2 | 0.997349 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 6 | 30.444444 | 0.000000 | 30.444444 | 33.375000 | 28.750000 | 24.457525 | 4 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 6 | 386.069444 | 110.208333 | 275.861111 | 150.083334 | 236.375000 | 370.779904 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.218379 |
| cpu_cycles | 6 | 21960.027778 | 8708.138889 | 13251.888889 | 24348.000000 | 15833.312500 | 19158.103025 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.715690 |
| instructions | 6 | 4157.708333 | 1108.125000 | 3049.583333 | 3919.583333 | 3509.312500 | 3419.876619 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.265234 |
| l1i_read_access | 6 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 6 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
