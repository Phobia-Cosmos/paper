# Summary: if25_rdcycle_r4_20260316__train_conditional__victim_nonbranch

## Meta

- g_sink: `61934616`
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
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-20540`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_nonbranch | 4 | 1155325.072917 | 1155376.807292 | -51.734375 | 132.812500 | -51.734375 | 1170.364861 | 2 | 2 | -362.750000 | -404.500000 | 1/3 | 1.000052 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 13.916667 | 24.458333 | -10.541666 | 1.291667 | -10.541666 | 43.706188 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 269.062500 | 298.895833 | -29.833333 | -57.875000 | -29.833333 | 666.683586 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 6570.291667 | 14925.687500 | -8355.395833 | -13392.333334 | -8355.395833 | 23518.438203 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 2082.062500 | 4064.625000 | -1982.562500 | -3901.458334 | -1982.562500 | 6819.456170 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
