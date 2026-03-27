# Summary: full_if_matrix_rdcycle_r8_20260315__train_conditional__victim_direct

## Meta

- g_sink: `64069680`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; probe the training conditional target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-24636`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_direct | 8 | 1117805.942708 | 1117643.684896 | 162.257813 | 81.281250 | 0.673611 | 2219.439206 | 4 | 4 | 1085.625000 | 768.500000 | 4/4 | 0.999845 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 0.000000 | 14.562500 | -14.562500 | 0.000000 | -11.097222 | 20.084490 | 0 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 79.593750 | 175.520833 | -95.927083 | 0.000000 | -72.916667 | 298.486336 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.055327 |
| cpu_cycles | 8 | 6728.989583 | 16258.947917 | -9529.958334 | -8775.291667 | -11668.000000 | 16210.916862 | 1 | 5 | 0.000000 | 0.000000 | 0/0 | 0.166033 |
| instructions | 8 | 795.687500 | 2259.916667 | -1464.229167 | 0.000000 | -1599.472222 | 3380.557815 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.040963 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
