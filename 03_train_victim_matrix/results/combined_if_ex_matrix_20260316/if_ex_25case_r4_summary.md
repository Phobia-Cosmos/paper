# IF / EX 25-case combined summary

- IF summary: `03_train_victim_matrix/results/full_if_matrix_20260309/summary/if25_rdcycle_r4_20260316_summary.csv`
- EX summary: `03_train_victim_matrix/results/full_ex_matrix_20260316/summary/ex25_rdcycle_r4_20260316_summary.csv`

| case | IF Δmean(c-a) | IF Δmedian | IF p/n | IF class | EX Δmean(c-a) | EX Δmedian | EX p/n | EX class |
|---|---:|---:|---:|---|---:|---:|---:|---|
| train_nonbranch__victim_nonbranch | -1169.68750025 | -750.4895835 | 0/4 | negative | 7718.885416499999 | 7677.416666499999 | 4/0 | positive |
| train_nonbranch__victim_direct | -11.83854174999999 | 51.04166650000002 | 2/2 | mixed | 448.80729175 | 444.9895835 | 4/0 | positive |
| train_nonbranch__victim_indirect | -944.21874975 | -843.1666665 | 1/3 | negative | 736.5625 | 820.5625 | 4/0 | positive |
| train_nonbranch__victim_conditional | -1695.4947917500003 | -2814.3020834999998 | 1/3 | negative | 388.890625 | 424.1979165 | 4/0 | positive |
| train_nonbranch__victim_ret | -685.3020835000001 | -1002.697917 | 1/3 | negative | 469.08333325 | 409.0729165 | 4/0 | positive |
| train_direct__victim_nonbranch | 333.17708349999987 | 373.6875 | 2/2 | mixed | 7926.328125 | 7981.020833500001 | 4/0 | positive |
| train_direct__victim_direct | -160.671875 | -1051.3541665 | 1/3 | negative | 162.23437524999997 | 280.7708335 | 3/1 | positive |
| train_direct__victim_indirect | -1617.265625 | -669.28125 | 2/2 | mixed | 55.744791750000005 | -99.01041649999999 | 1/3 | mixed |
| train_direct__victim_conditional | 607.7291667499999 | 591.7708335 | 2/2 | mixed | 341.98437475000003 | 354.6041665 | 4/0 | positive |
| train_direct__victim_ret | 527.05729175 | -126.87500000000001 | 2/2 | mixed | 370.4322915 | 415.0729165 | 4/0 | positive |
| train_indirect__victim_nonbranch | -840.77604175 | -1234.1145835 | 1/3 | negative | 7454.817708500001 | 7530.552083500001 | 4/0 | positive |
| train_indirect__victim_direct | 674.2291665 | 60.729166500000005 | 2/2 | mixed | 239.01041650000002 | 184.2604165 | 3/1 | positive |
| train_indirect__victim_indirect | 776.59375 | 694.7083335 | 2/2 | mixed | 205.015625 | 189.17708349999998 | 3/1 | positive |
| train_indirect__victim_conditional | -1659.9791665 | -1631.1875 | 0/4 | negative | 214.27604150000002 | 182.4375 | 3/1 | positive |
| train_indirect__victim_ret | -603.0260414999999 | 266.375 | 2/2 | mixed | 531.7083335 | 549.572917 | 4/0 | positive |
| train_conditional__victim_nonbranch | -51.734375 | 132.8125 | 2/2 | mixed | 7589.4739585 | 7503.625 | 4/0 | positive |
| train_conditional__victim_direct | -653.484375 | -591.4791665 | 2/2 | mixed | 497.2239585 | 500.19791699999996 | 4/0 | positive |
| train_conditional__victim_indirect | -2563.9739582499997 | -3168.90625 | 1/3 | negative | 433.2083335 | 380.7083335 | 3/1 | positive |
| train_conditional__victim_conditional | -1335.0625 | -613.15625 | 1/3 | negative | 395.7291665 | 367.5729165 | 4/0 | positive |
| train_conditional__victim_ret | -3122.98437475 | -3009.895833 | 0/4 | negative | 495.6875 | 440.7916665 | 4/0 | positive |
| train_ret__victim_nonbranch | -1049.99479175 | -607.34375 | 1/3 | negative | 7665.6875 | 7624.625 | 4/0 | positive |
| train_ret__victim_direct | -246.45833349999998 | 254.94791650000002 | 3/1 | mixed | 423.44270825 | 474.5729165 | 4/0 | positive |
| train_ret__victim_indirect | -3183.4114585000007 | -2915.6458335 | 0/4 | negative | 411.6822915 | 421.989583 | 4/0 | positive |
| train_ret__victim_conditional | -566.7656250000001 | 552.75 | 3/1 | mixed | 124.96874974999999 | 212.05208299999998 | 3/1 | positive |
| train_ret__victim_ret | 1237.31770825 | 776.0104165 | 3/1 | positive | 425.36458325 | 380.96875 | 4/0 | positive |
