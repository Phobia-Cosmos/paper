# Summary: if25_rdcycle_r8_20260318_repeat2__train_nonbranch__victim_conditional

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
| train_nonbranch__victim_conditional | 8 | 1128837.800781 | 1128495.355469 | 342.445312 | 455.687500 | 541.408854 | 1118.939624 | 7 | 1 | 1013.875000 | 921.000000 | 6/2 | 0.999692 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 17.958333 | 16.791667 | 1.166667 | -14.750000 | -0.875000 | 38.021695 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 316.937500 | 191.989583 | 124.947917 | 91.333333 | 124.083333 | 430.196608 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.090729 |
| cpu_cycles | 8 | 19357.322917 | 16247.833333 | 3109.489584 | 18154.541667 | 4341.097222 | 30478.885919 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.075840 |
| instructions | 8 | 4538.406250 | 2416.895833 | 2121.510417 | 4247.666667 | 2822.277778 | 5669.604516 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.083005 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
