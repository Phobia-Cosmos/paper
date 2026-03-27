# Summary: if25_rdcycle_r4_20260316__train_direct__victim_nonbranch

## Meta

- g_sink: `22097944`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-28732`
- warmup: `8`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_nonbranch | 4 | 1126409.031250 | 1126075.854167 | 333.177083 | 373.687500 | 333.177083 | 2707.957009 | 2 | 2 | 332.500000 | -477.000000 | 2/2 | 0.999653 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 24.125000 | 27.375000 | -3.250000 | -4.750000 | -3.250000 | 44.875522 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.317857 |
| branches | 4 | 223.500000 | 311.937500 | -88.437500 | 82.208333 | -88.437500 | 418.847619 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.183533 |
| cpu_cycles | 4 | 20552.875000 | 10027.854166 | 10525.020834 | 15640.250000 | 10525.020833 | 23364.221072 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.205895 |
| instructions | 4 | 5292.833333 | 2494.708333 | 2798.125000 | 4250.583333 | 2798.125000 | 5916.123169 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.175874 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
