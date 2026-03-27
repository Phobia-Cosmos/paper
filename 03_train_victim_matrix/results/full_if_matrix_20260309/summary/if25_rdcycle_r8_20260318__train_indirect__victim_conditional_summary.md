# Summary: if25_rdcycle_r8_20260318__train_indirect__victim_conditional

## Meta

- g_sink: `133583920`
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
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-32828`
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_conditional | 8 | 1118944.730469 | 1118728.451172 | 216.279297 | 493.617188 | 341.552083 | 922.547909 | 6 | 2 | -201.750000 | -213.000000 | 3/5 | 0.999806 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 13.989583 | 13.843750 | 0.145833 | 0.000000 | -0.847222 | 29.543422 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.141715 |
| branches | 8 | 175.114583 | 125.656250 | 49.458333 | 0.000000 | 36.236111 | 332.040911 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.063785 |
| cpu_cycles | 8 | 12651.322917 | 15586.010417 | -2934.687500 | 0.000000 | -4254.861111 | 15627.435834 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.459666 |
| instructions | 8 | 2343.218750 | 1831.520833 | 511.697917 | 736.375000 | 673.277778 | 4485.906170 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.055659 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
