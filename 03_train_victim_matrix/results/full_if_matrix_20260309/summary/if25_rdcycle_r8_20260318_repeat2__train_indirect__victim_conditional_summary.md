# Summary: if25_rdcycle_r8_20260318_repeat2__train_indirect__victim_conditional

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
| train_indirect__victim_conditional | 8 | 1126828.648438 | 1124275.246094 | 2553.402344 | 2749.359375 | 2734.179688 | 1564.619405 | 7 | 1 | 4091.125000 | 4470.500000 | 7/1 | 0.997735 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 28.322917 | 15.333333 | 12.989583 | 11.125000 | 13.319444 | 34.194436 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.619398 |
| branches | 8 | 495.770833 | 372.635417 | 123.135417 | 70.041667 | 113.250000 | 327.206306 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.840852 |
| cpu_cycles | 8 | 24641.291667 | 17315.885417 | 7325.406250 | 11181.583334 | 6964.375000 | 22996.403170 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.628905 |
| instructions | 8 | 5185.343750 | 3401.291667 | 1784.052084 | 1351.166667 | 1824.027778 | 3790.816886 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.940797 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
