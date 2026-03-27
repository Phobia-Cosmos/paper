# Summary: if25_rdcycle_r8_20260318_repeat2__train_conditional__victim_nonbranch

## Meta

- g_sink: `88429592`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; probe the training conditional target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-20540`
- warmup: `12`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_nonbranch | 8 | 1157276.734375 | 1156209.484375 | 1067.250000 | 553.242188 | 816.244792 | 2529.386166 | 4 | 4 | 2298.375000 | 967.000000 | 6/2 | 0.999139 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 22.041667 | 19.833333 | 2.208333 | 0.000000 | 1.875000 | 22.987164 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.405049 |
| branches | 8 | 197.979167 | 343.125000 | -145.145833 | 0.000000 | -165.263889 | 394.152578 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 1.122429 |
| cpu_cycles | 8 | 14067.666667 | 18303.041667 | -4235.375000 | 2068.000000 | -1869.722222 | 25438.839705 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.548277 |
| instructions | 8 | 3228.500000 | 3760.385417 | -531.885417 | 278.125000 | 427.236111 | 5839.631329 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.558493 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
