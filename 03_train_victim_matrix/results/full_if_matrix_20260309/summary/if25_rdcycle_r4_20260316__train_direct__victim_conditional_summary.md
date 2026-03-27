# Summary: if25_rdcycle_r4_20260316__train_direct__victim_conditional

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
| train_direct__victim_conditional | 4 | 1112198.963542 | 1111591.234375 | 607.729167 | 591.770833 | 607.729167 | 2857.271826 | 2 | 2 | 1066.250000 | 704.500000 | 2/2 | 0.999466 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 12.125000 | 2.208333 | 9.916667 | 6.875000 | 9.916667 | 16.441500 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 105.041667 | 0.000000 | 105.041667 | 0.000000 | 105.041667 | 181.937504 | 1 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 9976.458333 | 7226.416667 | 2750.041666 | 6158.625000 | 2750.041666 | 20725.173260 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 828.875000 | 1679.062500 | -850.187500 | 0.000000 | -850.187500 | 3647.234540 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
