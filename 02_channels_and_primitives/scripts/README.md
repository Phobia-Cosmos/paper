# 02_channels_and_primitives/scripts

当前只保留一个仍然**确实需要**的脚本：

- `gen_btb_stubs.py`

## 为什么它需要保留

`Makefile` 会直接调用它生成：
- `src/generated_btb_stubs.S`

因此它是构建 `exp_train_probe_transient_v1` 所需的生成脚本，不应删除。

## 为什么旧 bash 脚本已删除

原来的：
- `run_train_probe_method2.sh`

只是早期 method2 的一次性自动化包装：
- 不是当前主线 L1/L2 PP 实验必需；
- 不被 Makefile 依赖；
- 默认板名、目录和结果组织方式都偏历史遗留。

因此它**不是必须的**，已删除以减少目录噪声。
