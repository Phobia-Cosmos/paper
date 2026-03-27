# Summary: if25_rdcycle_r8_20260318_repeat2__train_indirect__victim_ret

## Meta

- g_sink: `129909808`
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
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-41020`
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_ret | 8 | 1161969.052734 | 1161141.126953 | 827.925781 | -108.187500 | 419.882812 | 1968.327149 | 4 | 4 | 1440.375000 | 1350.000000 | 6/2 | 0.999255 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 11.802083 | 12.854167 | -1.052083 | 0.000000 | 0.166667 | 28.296758 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.441296 |
| branches | 8 | 239.333333 | 171.635417 | 67.697917 | 0.000000 | 109.333334 | 448.901945 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.479965 |
| cpu_cycles | 8 | 15298.562500 | 19557.010417 | -4258.447917 | -6165.458333 | -5366.430556 | 19097.396018 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 1.221365 |
| instructions | 8 | 2923.947917 | 3099.000000 | -175.052083 | 0.000000 | -147.486111 | 4029.177711 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.908902 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
