# Summary: full_if_matrix_rdcycle_r8_20260315__train_indirect__victim_indirect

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
| train_indirect__victim_indirect | 8 | 1139624.197917 | 1138188.067708 | 1436.130208 | 1273.416667 | 1519.399306 | 2295.228463 | 7 | 1 | 2987.500000 | 2418.000000 | 7/1 | 0.998699 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 16.416667 | 18.416667 | -2.000000 | 0.000000 | -0.916667 | 18.106120 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.415132 |
| branches | 8 | 317.718750 | 314.510417 | 3.208333 | 0.000000 | -21.013889 | 180.246484 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.505790 |
| cpu_cycles | 8 | 18568.145833 | 23137.760417 | -4569.614583 | -2569.791666 | -5000.375000 | 15784.115866 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.688524 |
| instructions | 8 | 3703.729167 | 2680.250000 | 1023.479167 | 0.000000 | 564.361111 | 2864.789786 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.496275 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
