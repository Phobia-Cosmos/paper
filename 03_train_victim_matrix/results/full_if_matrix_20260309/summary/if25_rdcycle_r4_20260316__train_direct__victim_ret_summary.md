# Summary: if25_rdcycle_r4_20260316__train_direct__victim_ret

## Meta

- g_sink: `43858480`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-57404`
- warmup: `8`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_ret | 4 | 1120813.942708 | 1120286.885417 | 527.057292 | -126.875000 | 527.057292 | 1665.056820 | 2 | 2 | 991.000000 | 644.500000 | 3/1 | 0.999509 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 4.666667 | 26.166667 | -21.500000 | -17.250000 | -21.500000 | 19.097611 | 0 | 3 | 0.000000 | 0.000000 | 0/0 | 0.554688 |
| branches | 4 | 0.000000 | 282.979167 | -282.979167 | -253.333334 | -282.979167 | 286.068103 | 0 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 6970.375000 | 23650.729167 | -16680.354167 | -22627.750000 | -16680.354167 | 28291.108750 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 1680.479167 | 2415.541666 | -735.062500 | -2072.041666 | -735.062500 | 4760.398263 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
