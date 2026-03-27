# C910 Phantom 研究目录

我已经按当前这条 C910 / Phantom 研究主线，把 `paper/` 重新整理成带编号的英文目录。

## 当前主线

- `00_board_firmware/`：开发板固件、OpenSBI 变体、可刷写镜像、启动日志、手册摘录
- `01_board_enablement/`：开发板能力确认、`cache_ops` 模块、缓存基础资料；旧的 perf/预测器基线已归档
- `02_channels_and_primitives/`：缓存观测通道与早期攻击原语实验
- `03_train_victim_matrix/`：训练指令 / victim 指令组合与预测开关 A/B 观测
- `04_predictor_reverse_engineering/`：BTB/BHT/IBP/RAS 逆向分析
- `05_spectre_v1_validation/`：Spectre v1 原语验证与 C910 适配
- `90_reference_x86/`：只保留少量对 C910 方法迁移仍有价值的 x86 参考代码

## 本次整理决策

保留并重命名 / 融合：
- `boot` -> `00_board_firmware/`
- `riscv/rsb_depth_check_riscv` + `perf_framework_bundle` -> `01_board_enablement/`
- `c910_security_lab` -> `02_channels_and_primitives/`
- `训练与victim组合` -> `03_train_victim_matrix/`
- `逆向分析` -> `04_predictor_reverse_engineering/`
- `inception` / `retbleed` 中仅保留 Phantom 相关参考代码 -> `90_reference_x86/`

直接删除：
- `demos/flush_reload_demo`
- `own_test`
- `Flush-Reload`
- `flush+reload-split`
- `riscv_retbleed_research`
- `riscv/tte_rsb`
- `inception` 中大部分与当前板子无关的 x86 利用链
- `retbleed` 中大部分与当前板子无关的 x86 利用链
- `CONTEXT.md`
- `SHADOW_AUTH_KASLR_QA_20260307.md`
- `conference-plan-2027.excalidraw`

额外清理：
- 删掉了活跃工作区里的本地 `bin/` 编译产物
- 删掉了 `01_board_enablement/c910_board_probe/untested/`
- 删掉了 `00_board_firmware/thead-u-boot/`，因为当前路径只需要保留可刷写镜像，不需要这整棵 U-Boot 源码/构建树

## 建议阅读顺序

1. `00_board_firmware/`
2. `01_board_enablement/`
3. `02_channels_and_primitives/`
4. `03_train_victim_matrix/`
5. `04_predictor_reverse_engineering/`
6. `90_reference_x86/`（只在需要借鉴 x86 论文方法时再看）
