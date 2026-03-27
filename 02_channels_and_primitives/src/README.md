# Stage-02 源码目录

这里只保留当前仍属于主线 review 范围的源码。

## 优先阅读

- `exp_train_probe_transient_v1.c`
- `exp_icache_evset.c`
- `exp_icache_evset_pure.c`
- `exp_icache_target_states_pp.c`
- `exp_dcache_evset.c`
- `timer_backend.c`（兼容 shim；真正实现见 `../../timer_backend.c`）

## 其余说明

- `exp_probe_capabilities.c`：环境与计时能力基线探测
- `exp_icache_frontend.c`：前端/I-cache 基础可观测性实验
- `exp_icache_target_states_pp.c`：三类目标地址（unmapped/NX/X）与 I-cache Prime+Probe scaffold
- `generated_btb_stubs.S`：由 `../scripts/gen_btb_stubs.py` 生成

早期 BTB/RAS/IPC/secret-recovery 相关源码已移到：

- `../archive/legacy_20260316/src/`
