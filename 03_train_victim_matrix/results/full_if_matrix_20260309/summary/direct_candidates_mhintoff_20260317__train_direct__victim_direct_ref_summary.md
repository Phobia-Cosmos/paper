# Summary: direct_candidates_mhintoff_20260317__train_direct__victim_direct_ref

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
| train_direct__victim_direct | 6 | 1132359.169271 | 1132129.070312 | 230.098958 | 314.812500 | 316.675781 | 1572.458505 | 3 | 3 | 118.166667 | 269.000000 | 4/2 | 0.999818 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 6 | 19.125000 | 23.875000 | -4.750000 | -6.958334 | -4.354167 | 27.053916 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.759377 |
| branches | 6 | 199.055556 | 461.569444 | -262.513889 | -434.375000 | -302.625000 | 366.933960 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 1.315135 |
| cpu_cycles | 6 | 9987.222222 | 21405.611111 | -11418.388889 | -5494.583334 | -6830.000000 | 23776.862572 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.826293 |
| instructions | 6 | 2543.944444 | 4111.708333 | -1567.763889 | -1102.708333 | -1511.458333 | 4074.888247 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.665579 |
| l1i_read_access | 6 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 6 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
