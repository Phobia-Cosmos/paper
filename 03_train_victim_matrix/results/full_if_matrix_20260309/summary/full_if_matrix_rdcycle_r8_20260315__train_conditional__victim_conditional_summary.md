# Summary: full_if_matrix_rdcycle_r8_20260315__train_conditional__victim_conditional

## Meta

- g_sink: `51467312`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; probe the training conditional target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-41020`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_conditional | 8 | 1146026.601562 | 1141653.885417 | 4372.716146 | 1549.989583 | 1514.336806 | 10884.732081 | 6 | 2 | 5171.375000 | 2864.000000 | 5/3 | 0.996171 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 3.864583 | 13.333333 | -9.468750 | 0.000000 | -9.250000 | 23.481263 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 120.937500 | 150.229167 | -29.291667 | 0.000000 | -36.930555 | 175.037952 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.113979 |
| cpu_cycles | 8 | 14131.218750 | 4853.989583 | 9277.229167 | 4776.833334 | 7989.861111 | 10100.016494 | 5 | 0 | 0.000000 | 0.000000 | 0/0 | 0.189207 |
| instructions | 8 | 1992.260417 | 1199.145833 | 793.114583 | 0.000000 | 598.111111 | 1979.250125 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.134425 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
