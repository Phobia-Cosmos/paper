# Summary: pc_relative_mirror_rdcycle_r8_20260314_train_conditional__victim_ret

## Meta

- g_sink: `110947376`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `Probe mirrored C' at victim-relative displacement matching training C; A->C=4036 bytes, B->C'=4036 bytes`
- samples: `24`
- scenario_reps: `128`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is taken `beq zero, zero, C`; probe mirrored C' at the same PC-relative displacement from B`
- train_reps: `1024`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source B is `ret`; mirrored C' is never architecturally reached if the return executes normally`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4036`
- warmup: `6`

## Address Layout

- probe_target: `0x1f000`
- train_source: `0x1403c`
- victim_source: `0x1e03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_ret | 8 | 583279.380208 | 583290.161458 | -10.781250 | 741.541667 | 157.798611 | 2582.346628 | 5 | 3 | 409.625000 | 403.500000 | 6/2 | 1.000023 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 36.135417 | 8.500000 | 27.635417 | 36.791667 | 29.722222 | 38.517040 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 488.781250 | 117.927083 | 370.854167 | 504.666667 | 384.000000 | 530.761182 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 25851.833333 | 7284.906250 | 18566.927083 | 15589.791667 | 18686.041667 | 18204.281566 | 7 | 1 | 0.000000 | 0.000000 | 0/0 | 0.373780 |
| instructions | 8 | 5602.177083 | 1795.104167 | 3807.072917 | 3799.250000 | 3698.694444 | 5214.207227 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.271200 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
