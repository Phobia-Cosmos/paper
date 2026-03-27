# Summary: if25_rdcycle_r8_20260318__train_indirect__victim_nonbranch

## Meta

- g_sink: `160764952`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With indirect training, probe the training indirect target rather than the victim's architectural path`
- samples: `64`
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
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_nonbranch | 8 | 1158661.816406 | 1158158.513672 | 503.302734 | 600.140625 | 547.682292 | 952.885026 | 6 | 2 | 773.875000 | 429.500000 | 6/2 | 0.999563 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 23.437500 | 0.000000 | 23.437500 | 7.791666 | 13.430555 | 34.273784 | 4 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 265.187500 | 86.843750 | 178.343750 | 0.000000 | 48.513889 | 379.220027 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.127430 |
| cpu_cycles | 8 | 19557.145833 | 10919.406250 | 8637.739583 | 395.583333 | 8098.472222 | 19195.209493 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.660597 |
| instructions | 8 | 3138.968750 | 1717.500000 | 1421.468750 | 0.000000 | 1019.722222 | 4356.321575 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.528556 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
