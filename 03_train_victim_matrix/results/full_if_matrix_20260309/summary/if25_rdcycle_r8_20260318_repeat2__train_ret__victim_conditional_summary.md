# Summary: if25_rdcycle_r8_20260318_repeat2__train_ret__victim_conditional

## Meta

- g_sink: `126726448`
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
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-28724`
- warmup: `12`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_conditional | 8 | 1165907.349609 | 1167178.275391 | -1270.925781 | -549.343750 | 51.356771 | 6908.723816 | 3 | 5 | -1294.250000 | 536.500000 | 4/4 | 1.001022 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 25.000000 | 9.145833 | 15.854167 | 0.750000 | 10.833333 | 33.277708 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.410687 |
| branches | 8 | 314.500000 | 243.520833 | 70.979167 | 0.000000 | 72.222222 | 403.823206 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.497553 |
| cpu_cycles | 8 | 17028.822917 | 23478.843750 | -6450.020833 | -13994.375000 | -8371.305556 | 21424.533911 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.971184 |
| instructions | 8 | 4176.822917 | 4841.541667 | -664.718750 | -1450.041667 | -941.277778 | 4687.755001 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.889035 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
