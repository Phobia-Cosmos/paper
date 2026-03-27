# Summary: if25_rdcycle_r4_20260316__train_direct__victim_indirect

## Meta

- g_sink: `29704240`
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
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-41020`
- warmup: `8`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_indirect | 4 | 1106932.052083 | 1108549.317708 | -1617.265625 | -669.281250 | -1617.265625 | 4310.897639 | 2 | 2 | -699.000000 | 814.500000 | 3/1 | 1.001461 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 18.125000 | 14.166667 | 3.958333 | 16.500000 | 3.958333 | 38.071274 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 271.291667 | 156.125000 | 115.166667 | 143.708334 | 115.166667 | 513.799623 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 14963.166667 | 31727.541667 | -16764.375000 | -24535.416667 | -16764.375000 | 36440.630200 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.267439 |
| instructions | 4 | 3816.770833 | 3062.770833 | 754.000000 | 434.375000 | 754.000000 | 6981.345168 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
