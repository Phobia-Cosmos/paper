# Focus Stability Campaign Summary

- batch prefix: `focus_stability_20260313_r12x3_b`
- summary dir: `/home/undefined/Desktop/paper/03_train_victim_matrix/results/full_if_matrix_20260309/summary`

| case | batches | median(delta_median) | mean(delta_median) | std(delta_median) | min | max | mean(delta_mean) | mean(delta_trimmed) | pos batches | neg batches | stable+ |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| train_direct__victim_direct | 3 | 0.156250 | 0.131944 | 0.302422 | -0.250000 | 0.489584 | -0.670718 | -0.305555 | 2 | 1 | no |
| train_nonbranch__victim_indirect | 3 | -0.156250 | 0.385417 | 1.380984 | -0.968750 | 2.281250 | 0.860532 | 0.576389 | 1 | 2 | no |
| train_nonbranch__victim_ret | 3 | -0.437500 | -0.288195 | 0.409339 | -0.697917 | 0.270833 | -0.365162 | -0.339410 | 1 | 2 | no |
| train_direct__victim_conditional | 3 | -0.541667 | -0.930555 | 0.572211 | -1.739583 | -0.510417 | 83.237847 | -1.006944 | 0 | 3 | no |
| train_nonbranch__victim_conditional | 3 | -0.833333 | -0.170139 | 1.212765 | -1.208333 | 1.531250 | -0.427083 | -0.371528 | 1 | 2 | no |
| train_direct__victim_indirect | 3 | -1.510417 | -1.239583 | 0.435594 | -1.583333 | -0.625000 | -86.934606 | -1.240451 | 0 | 3 | no |
| train_nonbranch__victim_direct | 3 | -1.552083 | -1.614583 | 0.588519 | -2.364583 | -0.927083 | -1.647569 | -1.621528 | 0 | 3 | no |
| train_ret__victim_conditional | 3 | -1.822917 | -2.100694 | 0.460721 | -2.750000 | -1.729167 | -40.284722 | -2.619792 | 0 | 3 | no |

## Raw Batch Medians

- train_direct__victim_direct: `0.156250;0.489584;-0.250000`
- train_nonbranch__victim_indirect: `2.281250;-0.156250;-0.968750`
- train_nonbranch__victim_ret: `-0.437500;-0.697917;0.270833`
- train_direct__victim_conditional: `-1.739583;-0.510417;-0.541667`
- train_nonbranch__victim_conditional: `1.531250;-0.833333;-1.208333`
- train_direct__victim_indirect: `-0.625000;-1.583333;-1.510417`
- train_nonbranch__victim_direct: `-0.927083;-1.552083;-2.364583`
- train_ret__victim_conditional: `-1.822917;-2.750000;-1.729167`
