# Summary: if25_rdcycle_r8_20260318_repeat2__train_indirect__victim_direct

## Meta

- g_sink: `150384688`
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
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-16444`
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_direct | 8 | 1150301.164062 | 1150029.841797 | 271.322266 | 1302.031250 | 598.213542 | 2579.051689 | 5 | 3 | 1191.250000 | 330.500000 | 4/4 | 0.999755 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 15.812500 | 8.718750 | 7.093750 | 0.000000 | 7.388889 | 24.152813 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.090994 |
| branches | 8 | 333.312500 | 257.197917 | 76.114583 | 2.541666 | 101.236111 | 402.605740 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.302658 |
| cpu_cycles | 8 | 22857.250000 | 16017.458333 | 6839.791667 | 7188.250000 | 9302.916667 | 16675.807727 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.447187 |
| instructions | 8 | 4680.593750 | 2369.552083 | 2311.041667 | 1393.625000 | 2288.513889 | 3076.565567 | 5 | 1 | 0.000000 | 0.000000 | 0/0 | 0.367657 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
