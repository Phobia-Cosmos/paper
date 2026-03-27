# Summary: if25_rdcycle_r4_20260316__train_ret__victim_conditional

## Meta

- g_sink: `85090608`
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
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-28724`
- warmup: `8`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_conditional | 4 | 1143447.401042 | 1144014.166667 | -566.765625 | 552.750000 | -566.765625 | 2306.622530 | 3 | 1 | -948.000000 | -907.000000 | 1/3 | 1.000505 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 6.041667 | 37.041667 | -31.000000 | -48.250000 | -31.000000 | 31.881236 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 58.166667 | 497.062500 | -438.895833 | -652.250000 | -438.895833 | 388.548865 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 6567.333333 | 32052.791667 | -25485.458333 | -26610.916667 | -25485.458333 | 19783.791985 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.216063 |
| instructions | 4 | 395.250000 | 6006.687500 | -5611.437500 | -5672.000000 | -5611.437500 | 473.269848 | 0 | 4 | 0.000000 | 0.000000 | 0/0 | 1.044250 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
