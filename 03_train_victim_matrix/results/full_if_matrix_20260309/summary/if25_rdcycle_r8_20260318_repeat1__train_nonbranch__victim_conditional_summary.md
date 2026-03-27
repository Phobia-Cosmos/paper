# Summary: if25_rdcycle_r8_20260318_repeat1__train_nonbranch__victim_conditional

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
| train_nonbranch__victim_conditional | 8 | 1126015.578125 | 1124282.179688 | 1733.398438 | 1660.312500 | 1818.960938 | 2127.375047 | 7 | 1 | 883.875000 | 807.000000 | 6/2 | 0.998469 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 11.916667 | 20.604167 | -8.687500 | -11.166666 | -14.555555 | 39.309530 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 130.395833 | 252.510417 | -122.114583 | -100.500000 | -190.083333 | 475.390074 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 13007.447917 | 11427.645834 | 1579.802083 | -8699.833334 | -2144.527778 | 27729.327593 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 1010.677083 | 2126.437500 | -1115.760417 | -639.333333 | -1617.166667 | 3964.859617 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
