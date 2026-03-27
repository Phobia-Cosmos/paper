# Summary: full_if_matrix_rdcycle_r8_20260315__train_ret__victim_direct

## Meta

- g_sink: `117469232`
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
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-12340`
- warmup: `8`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_direct | 8 | 1138438.635417 | 1138719.322917 | -280.687500 | 523.906250 | -97.888889 | 1859.660320 | 5 | 3 | -18.750000 | -242.000000 | 4/4 | 1.000265 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 17.416667 | 14.197917 | 3.218750 | 7.666666 | 4.805555 | 28.880018 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.083707 |
| branches | 8 | 193.906250 | 312.145833 | -118.239583 | 60.583334 | -126.805556 | 444.278184 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.100927 |
| cpu_cycles | 8 | 9605.479166 | 11298.270833 | -1692.791667 | 1905.416667 | -244.611111 | 15030.455131 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.183657 |
| instructions | 8 | 2324.187500 | 2808.104167 | -483.916667 | 365.750000 | -196.277778 | 3506.679709 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.204980 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
