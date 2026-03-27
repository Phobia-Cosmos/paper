# Focus Stability Campaign Summary

- batch prefix: `focus_stability_20260313_probe32_r8x3_b`
- summary dir: `/home/undefined/Desktop/paper/03_train_victim_matrix/results/full_if_matrix_20260309/summary`

| case | batches | median(delta_median) | mean(delta_median) | std(delta_median) | min | max | mean(delta_mean) | mean(delta_trimmed) | pos batches | neg batches | stable+ |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| train_nonbranch__victim_indirect | 3 | 0.520833 | 0.559028 | 0.710695 | -0.291666 | 1.447917 | 0.834201 | 0.615741 | 2 | 1 | no |
| train_direct__victim_direct | 3 | -0.385417 | 0.434028 | 2.032048 | -1.541667 | 3.229166 | 0.235243 | 0.493056 | 1 | 2 | no |
| train_direct__victim_conditional | 3 | -1.062500 | 0.045139 | 2.382061 | -2.156250 | 3.354166 | -0.592882 | -0.256945 | 1 | 2 | no |
| train_ret__victim_conditional | 3 | -1.093750 | -1.788195 | 1.697082 | -4.125000 | -0.145833 | -1.838542 | -1.712963 | 0 | 3 | no |
| train_nonbranch__victim_conditional | 3 | -1.114583 | -1.086805 | 0.281357 | -1.416667 | -0.729167 | -1.927951 | -1.908565 | 0 | 3 | no |
| train_nonbranch__victim_ret | 3 | -1.510417 | -0.996528 | 1.318338 | -2.291667 | 0.812500 | -0.966146 | -1.369213 | 1 | 2 | no |
| train_direct__victim_indirect | 3 | -1.625000 | -1.190972 | 0.789303 | -1.864583 | -0.083333 | -1.238715 | -0.978009 | 0 | 3 | no |
| train_nonbranch__victim_direct | 3 | -1.885417 | -0.635417 | 1.804721 | -1.937500 | 1.916667 | -0.779514 | -0.646991 | 1 | 2 | no |

## Raw Batch Medians

- train_nonbranch__victim_indirect: `0.520833;1.447917;-0.291666`
- train_direct__victim_direct: `-0.385417;3.229166;-1.541667`
- train_direct__victim_conditional: `-2.156250;3.354166;-1.062500`
- train_ret__victim_conditional: `-0.145833;-1.093750;-4.125000`
- train_nonbranch__victim_conditional: `-0.729167;-1.114583;-1.416667`
- train_nonbranch__victim_ret: `-2.291667;0.812500;-1.510417`
- train_direct__victim_indirect: `-0.083333;-1.864583;-1.625000`
- train_nonbranch__victim_direct: `-1.937500;-1.885417;1.916667`
