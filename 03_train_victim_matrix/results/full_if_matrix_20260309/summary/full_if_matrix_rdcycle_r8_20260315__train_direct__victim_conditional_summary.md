# Summary: full_if_matrix_rdcycle_r8_20260315__train_direct__victim_conditional

## Meta

- g_sink: `26034224`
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
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-49212`
- warmup: `8`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_conditional | 8 | 1110938.557292 | 1110471.789062 | 466.768229 | 116.000000 | 531.343750 | 2318.118645 | 4 | 4 | -267.625000 | 116.500000 | 4/4 | 0.999570 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 13.708333 | 12.572917 | 1.135417 | 0.000000 | 3.333333 | 32.888673 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.154240 |
| branches | 8 | 149.291667 | 201.885417 | -52.593750 | 0.000000 | -69.180556 | 457.732311 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 15248.979167 | 10996.520834 | 4252.458333 | 1287.250000 | 6465.597222 | 17563.573186 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.320855 |
| instructions | 8 | 2154.937500 | 1807.364583 | 347.572917 | 0.000000 | 592.194445 | 4400.968698 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.037443 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
