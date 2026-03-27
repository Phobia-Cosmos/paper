# Summary: if25_rdcycle_r8_20260318_repeat2__train_direct__victim_conditional

## Meta

- g_sink: `28545072`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `64`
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
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_conditional | 8 | 1170119.664062 | 1168870.527344 | 1249.136719 | 1533.585938 | 1467.015625 | 1529.786838 | 6 | 2 | 604.625000 | 641.000000 | 6/2 | 0.998949 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 8.812500 | 9.770833 | -0.958333 | 0.000000 | -1.555555 | 27.271367 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 194.552083 | 272.093750 | -77.541667 | 0.000000 | -94.708333 | 415.393474 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.364075 |
| cpu_cycles | 8 | 10750.906250 | 20729.906250 | -9979.000000 | -24607.416667 | -10786.416667 | 26510.319383 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.577543 |
| instructions | 8 | 2626.697917 | 3322.000000 | -695.302083 | -2128.541666 | -929.166667 | 5260.101795 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.452282 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
