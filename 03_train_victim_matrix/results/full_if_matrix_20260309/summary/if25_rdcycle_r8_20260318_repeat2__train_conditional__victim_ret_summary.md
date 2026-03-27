# Summary: if25_rdcycle_r8_20260318_repeat2__train_conditional__victim_ret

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
| train_conditional__victim_ret | 8 | 1177764.789062 | 1175811.710938 | 1953.078125 | 2237.468750 | 2159.713542 | 2337.406646 | 6 | 2 | 4190.500000 | 6622.000000 | 6/2 | 0.998311 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 21.093750 | 12.145833 | 8.947917 | 11.625000 | 10.402778 | 28.533391 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.130700 |
| branches | 8 | 138.604167 | 92.447917 | 46.156250 | 69.833333 | 64.750000 | 279.570080 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 6464.375000 | 13078.333333 | -6613.958333 | 0.000000 | -5302.486111 | 21549.048051 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.031865 |
| instructions | 8 | 1802.416667 | 1595.031250 | 207.385417 | 860.250000 | 1232.486111 | 4432.071211 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.037620 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
