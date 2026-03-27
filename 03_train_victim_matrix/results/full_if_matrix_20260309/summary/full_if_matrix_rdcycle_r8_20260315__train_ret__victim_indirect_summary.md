# Summary: full_if_matrix_rdcycle_r8_20260315__train_ret__victim_indirect

## Meta

- g_sink: `117336112`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `272`
- probe_note: `With ret training, probe the training return-site continuation from the call/return pair`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a `ret`; probe the training return-site continuation`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-20532`
- warmup: `8`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_indirect | 8 | 1140976.218750 | 1140252.617188 | 723.601562 | 683.562500 | 703.309028 | 719.467321 | 7 | 1 | 822.125000 | 698.500000 | 7/1 | 0.999382 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 21.833333 | 11.656250 | 10.177083 | 22.416667 | 14.111111 | 23.608733 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.359513 |
| branches | 8 | 334.125000 | 207.770833 | 126.354166 | 180.750000 | 126.083333 | 326.685453 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.567578 |
| cpu_cycles | 8 | 9987.395834 | 20821.260417 | -10833.864583 | -13435.291666 | -11119.944444 | 26628.099631 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 1.642557 |
| instructions | 8 | 2788.302083 | 2740.052083 | 48.250000 | 796.833333 | 904.902778 | 5013.012987 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 1.079192 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
