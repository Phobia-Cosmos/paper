# Summary: if25_rdcycle_r8_20260318_repeat2__train_ret__victim_direct

## Meta

- g_sink: `159629360`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `272`
- probe_note: `With ret training, probe the training return-site continuation from the call/return pair`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a `ret`; probe the training return-site continuation`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-12340`
- warmup: `12`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_direct | 8 | 1155882.140625 | 1153823.478516 | 2058.662109 | 2297.039062 | 2293.085938 | 1449.043202 | 7 | 1 | 3434.000000 | 3042.500000 | 8/0 | 0.998236 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 8.572917 | 28.187500 | -19.614583 | -17.333333 | -18.263889 | 21.327878 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.970756 |
| branches | 8 | 73.052083 | 343.656250 | -270.604167 | -318.416667 | -254.388889 | 231.123715 | 0 | 5 | 0.000000 | 0.000000 | 0/0 | 1.172992 |
| cpu_cycles | 8 | 4228.927083 | 21095.364583 | -16866.437500 | -18256.375000 | -19645.722222 | 19170.318780 | 1 | 7 | 0.000000 | 0.000000 | 0/0 | 0.506428 |
| instructions | 8 | 1276.697917 | 4686.677083 | -3409.979167 | -4155.875000 | -4418.430556 | 4189.638866 | 1 | 7 | 0.000000 | 0.000000 | 0/0 | 0.725413 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
