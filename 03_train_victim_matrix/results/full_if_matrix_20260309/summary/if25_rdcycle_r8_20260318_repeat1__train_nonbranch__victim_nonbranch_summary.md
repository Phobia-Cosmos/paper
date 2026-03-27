# Summary: if25_rdcycle_r8_20260318_repeat1__train_nonbranch__victim_nonbranch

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
| train_nonbranch__victim_nonbranch | 8 | 1091799.806641 | 1091437.410156 | 362.396484 | 128.804688 | 121.375000 | 1620.125839 | 4 | 4 | 177.250000 | 518.000000 | 5/3 | 0.999678 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 10.333333 | 5.822917 | 4.510417 | 0.000000 | 6.069445 | 20.742947 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 319.572917 | 63.125000 | 256.447917 | 195.333333 | 226.583333 | 269.784707 | 5 | 0 | 0.000000 | 0.000000 | 0/0 | 0.094593 |
| cpu_cycles | 8 | 21656.968750 | 8942.322917 | 12714.645833 | 20448.000000 | 12650.694444 | 25170.588360 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.520645 |
| instructions | 8 | 3010.906250 | 1389.312500 | 1621.593750 | 786.750000 | 1816.583333 | 3623.124452 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.488301 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
