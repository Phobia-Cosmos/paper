# Summary: if25_rdcycle_r8_20260318__train_direct__victim_indirect

## Meta

- g_sink: `45060144`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-41020`
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_indirect | 8 | 1142275.152344 | 1140077.812500 | 2197.339844 | 2094.375000 | 2257.005208 | 1323.265992 | 7 | 1 | 1359.125000 | 1245.000000 | 7/1 | 0.998069 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 16.468750 | 20.375000 | -3.906250 | -11.750000 | -6.388889 | 34.617464 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.083191 |
| branches | 8 | 368.958333 | 400.427083 | -31.468750 | -198.833334 | -54.694444 | 594.587655 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.429067 |
| cpu_cycles | 8 | 20310.489583 | 18022.197917 | 2288.291667 | 8878.333334 | 2128.305555 | 19688.656427 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.985908 |
| instructions | 8 | 3285.500000 | 4473.562500 | -1188.062500 | -3205.791667 | -1712.722222 | 5144.095241 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.725905 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
