# Summary: if25_rdcycle_r8_20260318__train_direct__victim_conditional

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
| train_direct__victim_conditional | 8 | 1149383.669922 | 1147059.388672 | 2324.281250 | 1855.109375 | 1926.781250 | 2076.188907 | 7 | 1 | 2102.500000 | 1813.000000 | 6/2 | 0.997975 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 15.895833 | 12.062500 | 3.833333 | 0.000000 | 6.541667 | 35.778422 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 249.791667 | 190.479167 | 59.312500 | 102.000000 | 139.416666 | 554.855258 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 11585.593750 | 13662.750000 | -2077.156250 | 1597.458333 | -541.166667 | 22159.819231 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.111766 |
| instructions | 8 | 2199.291667 | 3341.822917 | -1142.531250 | 152.541666 | -983.430556 | 4872.253820 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.119433 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
