# Summary: if25_rdcycle_r8_20260318__train_indirect__victim_indirect

## Meta

- g_sink: `146691120`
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
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-24636`
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_indirect | 8 | 1143023.693359 | 1142632.023438 | 391.669922 | 626.078125 | 428.226562 | 701.611263 | 5 | 3 | 737.375000 | 636.500000 | 6/2 | 0.999658 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 17.187500 | 12.104167 | 5.083333 | 0.000000 | 4.861111 | 24.108515 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.637953 |
| branches | 8 | 538.312500 | 311.291667 | 227.020833 | 144.750000 | 249.486111 | 353.386655 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.824674 |
| cpu_cycles | 8 | 29279.708333 | 18754.625000 | 10525.083333 | 10238.375000 | 8168.916667 | 25036.287282 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.558973 |
| instructions | 8 | 6488.843750 | 2903.833333 | 3585.010417 | 2343.000000 | 3242.958333 | 5416.228732 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.378209 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
