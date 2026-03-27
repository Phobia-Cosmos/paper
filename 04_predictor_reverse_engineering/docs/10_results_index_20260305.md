# 结果索引（2026-03-05）

## A/B 固件对比（方法1）
- baseline 汇总：`01_board_enablement/predictor_ablation/results/opensbi_bht_btb_ab_20260305/summary/baseline_on_metrics_summary.md`
- ablation 汇总：`01_board_enablement/predictor_ablation/results/opensbi_bht_btb_ab_20260305/summary/ablation_off_metrics_summary.md`
- A/B 对比：`01_board_enablement/predictor_ablation/results/opensbi_bht_btb_ab_20260305/summary/ab_compare_cases.md`

## 训练->Probe（方法2）
- 5轮汇总：`02_channels_and_primitives/results/method2_train_probe_20260305/summary/method2_off_rounds5_summary.md`
- 5轮汇总（0x17f）：`02_channels_and_primitives/results/method2_train_probe_20260305/summary/method2_on_rounds5_summary.md`
- 10轮复测（0x17f）：`02_channels_and_primitives/results/method2_train_probe_20260305/summary/method2_on_rounds10_recheck_summary.md`
- off/on 对比：`02_channels_and_primitives/results/method2_train_probe_20260305/summary/method2_off_vs_on_compare.md`
- 单次可读输出样例：`02_channels_and_primitives/results/method2_train_probe_20260305/run_pretty_off_v2.txt`
- 单次可读输出样例（0x17f）：`02_channels_and_primitives/results/method2_train_probe_20260305/run_pretty_on_v1.txt`

## 复测（0x17f 当前在线）
- A/B脚本单侧复测汇总：`01_board_enablement/predictor_ablation/results/opensbi_bht_btb_ab_20260305/summary/baseline_on_recheck_20260305_metrics_summary.md`

## 分支训练 / victim 组合
- 相关代码、文档、结果已迁移到：`03_train_victim_matrix/`

## 说明文档
- 方法路线：`02_channels_and_primitives/docs/08_training_effect_two_methods.md`
- 方法2首轮结论：`02_channels_and_primitives/docs/09_method2_first_run_20260305.md`
- C实验注释规范：`04_predictor_reverse_engineering/docs/11_c_experiment_writing_contract.md`
- 总路线细化：`04_predictor_reverse_engineering/docs/12_phantom_riscv_master_plan_20260305.md`
