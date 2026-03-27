# Summary: if25_rdcycle_r4_20260316__train_indirect__victim_indirect

## Meta

- g_sink: `67241008`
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
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-24636`
- warmup: `8`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_indirect | 4 | 1113687.807292 | 1112911.213542 | 776.593750 | 694.708333 | 776.593750 | 2616.789523 | 2 | 2 | 528.500000 | 1380.500000 | 3/1 | 0.999307 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 9.041667 | 29.770833 | -20.729167 | -16.833333 | -20.729167 | 23.452625 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.226382 |
| branches | 4 | 341.541667 | 661.979167 | -320.437500 | -323.375000 | -320.437500 | 343.859475 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.718880 |
| cpu_cycles | 4 | 27683.000000 | 36757.354167 | -9074.354167 | -9286.708333 | -9074.354167 | 13939.071767 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 1.352707 |
| instructions | 4 | 6699.458333 | 7707.875000 | -1008.416667 | 360.833333 | -1008.416667 | 2750.051977 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 1.146121 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
