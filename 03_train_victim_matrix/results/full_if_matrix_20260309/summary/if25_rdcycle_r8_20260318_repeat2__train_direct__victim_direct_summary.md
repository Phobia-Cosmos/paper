# Summary: if25_rdcycle_r8_20260318_repeat2__train_direct__victim_direct

## Meta

- g_sink: `22540336`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-32828`
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_direct | 8 | 1149254.714844 | 1148638.207031 | 616.507812 | 594.375000 | 880.380208 | 2578.182368 | 5 | 3 | 971.125000 | 932.500000 | 6/2 | 0.999415 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 9.750000 | 22.833333 | -13.083333 | -6.708334 | -13.486111 | 26.133538 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.093301 |
| branches | 8 | 121.145833 | 374.989583 | -253.843750 | -251.416666 | -268.611111 | 351.114361 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.115597 |
| cpu_cycles | 8 | 14810.937500 | 17716.583333 | -2905.645833 | 2746.291666 | -3553.819444 | 18221.071186 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.382905 |
| instructions | 8 | 1919.416667 | 3304.229167 | -1384.812500 | 0.000000 | -1189.541667 | 3460.380574 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.183928 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
