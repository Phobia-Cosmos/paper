# Summary: full_if_matrix_rdcycle_r8_20260315__train_direct__victim_nonbranch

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
| train_direct__victim_nonbranch | 8 | 1139795.778646 | 1140108.674479 | -312.895833 | -187.395834 | -317.277778 | 1089.991685 | 2 | 6 | -839.875000 | -317.500000 | 3/5 | 1.000266 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 16.020833 | 22.093750 | -6.072917 | 0.000000 | -8.263889 | 33.478420 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.253689 |
| branches | 8 | 288.229167 | 207.395833 | 80.833333 | 88.708333 | 131.708333 | 328.021687 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.209149 |
| cpu_cycles | 8 | 13317.947917 | 6425.375000 | 6892.572917 | 6970.250000 | 8449.611111 | 15053.257597 | 5 | 1 | 0.000000 | 0.000000 | 0/0 | 0.166908 |
| instructions | 8 | 2553.020833 | 1661.937500 | 891.083333 | 901.791667 | 1423.194444 | 2927.053619 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.176482 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
