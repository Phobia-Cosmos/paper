# Summary: if25_rdcycle_r8_20260318__train_nonbranch__victim_conditional

## Meta

- g_sink: `411255856`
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
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `8`
- warmup: `12`

## Address Layout

- probe_target: `0x21044`
- train_source: `0x1303c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_conditional | 8 | 1108186.806641 | 1107975.068359 | 211.738281 | -87.234375 | 178.976562 | 1353.954848 | 4 | 4 | 119.500000 | -446.500000 | 3/5 | 0.999812 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 29.083334 | 16.562500 | 12.520834 | 18.125000 | 12.958334 | 43.572652 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.045037 |
| branches | 8 | 356.083333 | 195.093750 | 160.989583 | 305.458333 | 168.125000 | 429.822015 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.104675 |
| cpu_cycles | 8 | 16789.979167 | 9298.260417 | 7491.718750 | 21794.583333 | 9692.875000 | 21440.497064 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.063053 |
| instructions | 8 | 2944.322917 | 1552.260417 | 1392.062500 | 2254.125000 | 1579.944445 | 3580.199072 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.082466 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
