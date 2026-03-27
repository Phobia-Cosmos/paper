# Summary: if25_rdcycle_r4_20260316__train_indirect__victim_nonbranch

## Meta

- g_sink: `90819608`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With indirect training, probe the training indirect target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jalr x0, t0, 0`; probe the training indirect target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-12348`
- warmup: `8`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_nonbranch | 4 | 1119091.151042 | 1119931.927083 | -840.776042 | -1234.114583 | -840.776042 | 1097.270681 | 1 | 3 | 372.000000 | 578.500000 | 2/2 | 1.000742 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 26.416667 | 27.854167 | -1.437500 | -0.958334 | -1.437500 | 30.457186 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.575227 |
| branches | 4 | 404.145833 | 271.937500 | 132.208333 | 231.125000 | 132.208333 | 421.805463 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.324231 |
| cpu_cycles | 4 | 13051.145833 | 14269.583333 | -1218.437500 | -6227.500000 | -1218.437500 | 15353.635457 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.715897 |
| instructions | 4 | 3398.229167 | 1963.791667 | 1434.437500 | 1835.875000 | 1434.437500 | 3876.645665 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.284755 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
