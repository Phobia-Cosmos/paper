# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_conditional__victim_ret

## Meta

- g_sink: `350064688`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `Probe mirrored C' at victim-relative displacement matching training C; A->C=4036 bytes, B->C'=4036 bytes`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is taken `beq zero, zero, C`; probe mirrored C' at the same PC-relative displacement from B`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source B is `ret`; mirrored C' is never architecturally reached if the return executes normally`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x1f000`
- train_source: `0x1403c`
- victim_source: `0x1e03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_ret | 8 | 1148277.416667 | 1149452.208333 | -1174.791667 | -1417.135417 | -1250.388889 | 1320.297441 | 2 | 6 | -751.500000 | -1077.500000 | 3/5 | 1.001051 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 0.000000 | 13.531250 | -13.531250 | 0.000000 | -10.041667 | 18.680795 | 0 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 0.000000 | 320.145833 | -320.145833 | -85.833333 | -227.611111 | 413.660627 | 0 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 3612.093750 | 17898.031250 | -14285.937500 | -8092.166667 | -14891.111111 | 25361.158579 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 0.000000 | 3615.614583 | -3615.614583 | -2061.000000 | -2990.444445 | 4008.312516 | 0 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
