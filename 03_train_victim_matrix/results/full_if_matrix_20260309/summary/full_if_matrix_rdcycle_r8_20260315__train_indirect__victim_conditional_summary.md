# Summary: full_if_matrix_rdcycle_r8_20260315__train_indirect__victim_conditional

## Meta

- g_sink: `66716720`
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
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-32828`
- warmup: `8`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_conditional | 8 | 1141431.994792 | 1139840.833333 | 1591.161458 | 2213.322917 | 1787.364583 | 3865.495881 | 5 | 3 | 1916.000000 | 1624.500000 | 4/4 | 0.998601 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 25.812500 | 23.770833 | 2.041667 | -6.583334 | -10.916667 | 56.853934 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.314920 |
| branches | 8 | 383.906250 | 510.427083 | -126.520833 | 0.000000 | -139.500000 | 535.167695 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.238219 |
| cpu_cycles | 8 | 25432.552083 | 16294.947917 | 9137.604167 | 10922.000000 | 10788.652778 | 16063.184651 | 6 | 1 | 0.000000 | 0.000000 | 0/0 | 0.389371 |
| instructions | 8 | 5141.447917 | 4489.968750 | 651.479167 | 882.041667 | 1200.027778 | 3662.805724 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.447082 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
