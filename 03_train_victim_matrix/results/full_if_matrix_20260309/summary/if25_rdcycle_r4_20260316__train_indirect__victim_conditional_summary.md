# Summary: if25_rdcycle_r4_20260316__train_indirect__victim_conditional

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
| train_indirect__victim_conditional | 4 | 1124939.390625 | 1126599.369792 | -1659.979167 | -1631.187500 | -1659.979167 | 719.386447 | 0 | 4 | -1421.500000 | -1527.000000 | 1/3 | 1.001460 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 16.291667 | 13.708333 | 2.583333 | -8.208334 | 2.583333 | 28.970351 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.529829 |
| branches | 4 | 384.770833 | 280.958333 | 103.812500 | -24.291667 | 103.812500 | 340.714779 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.521469 |
| cpu_cycles | 4 | 13015.895833 | 12779.854166 | 236.041667 | -365.791667 | 236.041667 | 18751.160041 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.257398 |
| instructions | 4 | 3452.437500 | 4050.500000 | -598.062500 | -1252.833333 | -598.062500 | 4752.164893 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 1.721924 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
