# Summary: full_if_matrix_rdcycle_r8_20260315__train_ret__victim_conditional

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
| train_ret__victim_conditional | 8 | 1142144.140625 | 1141903.020833 | 241.119792 | 870.447917 | 58.083333 | 1968.741966 | 5 | 3 | 1008.250000 | 659.500000 | 5/3 | 0.999779 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 21.072917 | 22.114583 | -1.041667 | -0.500000 | -1.055555 | 38.513841 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.043238 |
| branches | 8 | 393.822917 | 314.104167 | 79.718750 | 207.833333 | 107.513889 | 439.275069 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.240440 |
| cpu_cycles | 8 | 20275.104167 | 10660.791667 | 9614.312500 | 12719.750000 | 12982.277778 | 16260.729517 | 6 | 1 | 0.000000 | 0.000000 | 0/0 | 0.260441 |
| instructions | 8 | 4285.802083 | 2677.760417 | 1608.041667 | 2110.208334 | 1745.875000 | 4737.171506 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.208120 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
