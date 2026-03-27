# 03 Train/Victim Matrix 文档索引

当前目录只保留**与 Stage-03 当前进度直接相关**的文档。

## 推荐阅读顺序

1. `13_riscv_standard_branch_instructions_and_icache_trace.md`  
   RISC-V 标准控制流指令分类与本阶段实验背景。

2. `21_shortlist_fw_ab_compare_20260309.md`  
   早期 `0x17f / 0x10f` predictor on/off 对照。

3. `22_experiment_design_corrections_20260313.md`  
   为什么原先一些 IF 设计会高估信号。

4. `23_full_matrix_rerun_and_validity_20260313.md`  
   全矩阵复测与有效性修正。

5. `25_postreboot_recovery_and_matrix_20260313.md`

6. `26_full_matrix_postreboot_r8_stability_20260313.md`

7. `27_robust_summary_and_focus_hi_20260313.md`

8. `28_focus_campaign_repeated_validation_20260313.md`

9. `29_three_campaign_stability_conclusion_20260313.md`

10. `30_stage03_overall_summary_20260313.md`  
    Stage-03 总结。

11. `31_stage03_layout_timer_registers_and_next_steps_20260313.md`  
    本轮补充：布局、`rdtime`、寄存器对照、pretty 字段解释、IF/ID/EX 下一步。

12. `32_if_strengthening_plan_pc_relative_mirror_and_perf_20260313.md`  
    新一轮 IF 增强：matrix 加 perf 辅证，以及 PC-relative 镜像 `C'` 二进制。

13. `33_if_order_balanced_rerun_and_deep_repeat_20260313.md`  
    修正 control/attack 固定顺序偏置后的 mirrored IF 复测，以及高 repetition 加深测试。

14. `34_perf_mmap_rdcycle_phantom_retest_20260314.md`  
    使用 `perf+mmap+rdcycle` 重新测试 Phantom 代码后的首轮结果。

15. `35_full_phantom_rerun_rdcycle_20260315.md`  
    全量重跑后的收敛结论。

16. `36_indirect_alias_followup_20260315.md`  
    indirect-training alias-control follow-up 的首轮收敛。

17. `37_indirect_alias_matrix_extension_20260316.md`  
    把 indirect alias follow-up 扩成 5-victim 子矩阵后的新结果。

18. `38_indirect_alias_exfr_direct_fixwarm_20260316.md`  
    indirect-train -> direct-victim 的 EX-FR 首轮 fix-warm 复测，结论为“当前仍不能支持 EX 成立”。

19. 分阶段 IF / ID / EX 验证程序（代码）

- `src/exp_nb_victim_if.c`：第一阶段，只证明 dead fall-through 是否被 fetch。
- `src/exp_nb_victim_id.c`：第二阶段，用 `INST_LDST(0x1e)` / `IDU_RF_INSTRUCTION(0x16)` 证明 decode。
- `src/exp_nb_victim_ex.c`：第三阶段，用 RAW perf + D-cache reload 证明 execute。
- `src/nb_stage_common.c`：上述三个程序共享的最小 helper。
