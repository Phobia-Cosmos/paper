# Summary: full_if_matrix_rdcycle_r8_20260315__train_indirect__victim_direct

## Meta

- g_sink: `80896048`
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
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-16444`
- warmup: `8`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_direct | 8 | 1115471.434896 | 1114229.377604 | 1242.057292 | 85.947917 | 1083.881944 | 4514.577430 | 4 | 4 | 3395.250000 | 1909.000000 | 4/4 | 0.998910 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 32.822916 | 18.322917 | 14.500000 | 21.375000 | 20.819444 | 29.915448 | 6 | 1 | 0.000000 | 0.000000 | 0/0 | 0.219407 |
| branches | 8 | 376.427083 | 344.072917 | 32.354167 | 235.458333 | 48.319444 | 511.036608 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.430374 |
| cpu_cycles | 8 | 13123.625000 | 21827.864583 | -8704.239583 | -8010.583333 | -8504.875000 | 14093.150257 | 2 | 6 | 0.000000 | 0.000000 | 0/0 | 0.933644 |
| instructions | 8 | 3191.510417 | 3889.781250 | -698.270833 | 559.541667 | -471.166667 | 4199.894925 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.617918 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
