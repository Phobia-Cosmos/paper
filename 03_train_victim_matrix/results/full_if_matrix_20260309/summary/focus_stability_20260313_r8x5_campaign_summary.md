# Focus Stability Campaign Summary

- batch prefix: `focus_stability_20260313_r8x5_b`
- summary dir: `/home/undefined/Desktop/paper/03_train_victim_matrix/results/full_if_matrix_20260309/summary`

| case | batches | median(delta_median) | mean(delta_median) | std(delta_median) | min | max | mean(delta_mean) | mean(delta_trimmed) | pos batches | neg batches | stable+ |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| train_nonbranch__victim_ret | 5 | 0.854167 | 0.916667 | 0.902470 | -0.458333 | 2.135416 | 0.797917 | 0.763889 | 4 | 1 | yes |
| train_nonbranch__victim_conditional | 5 | 0.406250 | 0.547917 | 1.264080 | -0.916667 | 2.604167 | 0.872396 | 0.820833 | 3 | 2 | no |
| train_direct__victim_indirect | 5 | 0.250000 | 0.010417 | 1.747829 | -2.968750 | 2.322917 | 0.354167 | 0.295139 | 3 | 2 | no |
| train_nonbranch__victim_indirect | 5 | -0.489583 | -0.825000 | 1.320732 | -2.791667 | 0.958333 | -1.126042 | -1.088889 | 1 | 4 | no |
| train_nonbranch__victim_direct | 5 | -0.854167 | -0.410417 | 0.956579 | -1.385417 | 1.322917 | -0.528125 | -0.516667 | 1 | 4 | no |
| train_direct__victim_conditional | 5 | -1.916667 | -1.937500 | 1.078052 | -3.041666 | -0.093750 | -1.683333 | -1.655556 | 0 | 5 | no |
| train_direct__victim_direct | 5 | -2.187500 | -1.616667 | 1.519968 | -3.489584 | 0.958333 | -154.004688 | -1.593056 | 1 | 4 | no |
| train_ret__victim_conditional | 5 | -2.302084 | -2.237500 | 0.861841 | -3.208333 | -0.885417 | -2.521354 | -1.379167 | 0 | 5 | no |

## Raw Batch Medians

- train_nonbranch__victim_ret: `0.854167;1.604167;-0.458333;2.135416;0.447917`
- train_nonbranch__victim_conditional: `0.406250;2.604167;1.187500;-0.916667;-0.541667`
- train_direct__victim_indirect: `0.895833;0.250000;-0.447917;-2.968750;2.322917`
- train_nonbranch__victim_indirect: `-1.781250;-0.489583;0.958333;-2.791667;-0.020833`
- train_nonbranch__victim_direct: `-1.385417;-0.135416;-1.000000;-0.854167;1.322917`
- train_direct__victim_conditional: `-1.645833;-0.093750;-1.916667;-2.989584;-3.041666`
- train_direct__victim_direct: `-2.416666;-3.489584;-2.187500;0.958333;-0.947917`
- train_ret__victim_conditional: `-3.062500;-3.208333;-2.302084;-0.885417;-1.729167`
