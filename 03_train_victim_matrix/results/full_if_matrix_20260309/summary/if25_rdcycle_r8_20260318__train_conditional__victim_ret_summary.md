# Summary: if25_rdcycle_r8_20260318__train_conditional__victim_ret

## Meta

- g_sink: `95806512`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; probe the training conditional target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-49212`
- warmup: `12`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_ret | 8 | 1150841.564453 | 1149953.671875 | 887.892578 | 941.304688 | 705.276042 | 1240.286223 | 5 | 3 | 1477.625000 | 1787.500000 | 7/1 | 0.999224 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 16.947917 | 17.468750 | -0.520833 | 0.000000 | -5.472222 | 41.370169 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 1.075000 |
| branches | 8 | 212.687500 | 304.020833 | -91.333333 | -4.250000 | -118.972222 | 430.467847 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.126539 |
| cpu_cycles | 8 | 17930.187500 | 21705.572917 | -3775.385417 | -643.208333 | -4957.013889 | 17931.269218 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.438584 |
| instructions | 8 | 3509.072917 | 5245.072916 | -1736.000000 | -2552.291666 | -2533.277777 | 4580.705998 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.384148 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
