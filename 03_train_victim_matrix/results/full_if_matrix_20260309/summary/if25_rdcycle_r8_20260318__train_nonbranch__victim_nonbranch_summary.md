# Summary: if25_rdcycle_r8_20260318__train_nonbranch__victim_nonbranch

## Meta

- g_sink: `205530136`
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
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4`
- warmup: `12`

## Address Layout

- probe_target: `0x1c040`
- train_source: `0x1303c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_nonbranch | 8 | 1108035.593750 | 1108317.359375 | -281.765625 | -1090.695312 | -430.130208 | 1594.192366 | 3 | 5 | 315.875000 | 316.500000 | 5/3 | 1.000296 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 9.447917 | 18.135417 | -8.687500 | -12.833334 | -9.000000 | 29.565011 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 207.156250 | 342.031250 | -134.875000 | -141.208334 | -146.277778 | 360.209555 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.417754 |
| cpu_cycles | 8 | 14035.656250 | 16017.406250 | -1981.750000 | -12369.416667 | -5567.541667 | 25628.914971 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.642612 |
| instructions | 8 | 3508.822917 | 3048.291667 | 460.531250 | -367.708333 | -203.930555 | 5533.490374 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.507394 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
