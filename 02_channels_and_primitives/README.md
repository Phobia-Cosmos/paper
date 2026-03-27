# 02 通道与攻击原语前置实验

当前目录已经收敛到两类内容：

1. **当前仍建议 review / 保留的主线代码**
2. **与主线直接对应的最新总结文档**

## 当前主线代码

### Timer / capability
- `src/timer_backend.c`（兼容 shim；主实现已收敛到 `../timer_backend.c` / `../timer_backend.h`）
- `src/exp_probe_capabilities.c`

### L2 Prime+Probe
- `src/exp_l2_prime_probe.c`

### L1 I-cache Prime+Probe
- `src/exp_icache_target_states_pp.c`
- `src/exp_icache_target_states_pp_singleline_min.c`

### 仍保留但更偏辅助 / 变体 / microbench
- `src/exp_icache_frontend.c`
- `src/exp_icache_evset.c`
- `src/exp_icache_evset_pure.c`
- `src/exp_dcache_evset.c`
- `src/exp_icache_target_states_pp_fifo*.c`
- `src/exp_icache_target_states_pp_witness.c`
- `src/exp_train_probe_transient_v1.c`

## 当前建议先看的文档

- `REVIEW_SUMMARY_20260323.md`
  - 总览：做过哪些实验、代码在哪、结果在哪
- `PP_COLLISION_NUMBERS_20260323.md`
  - L1/L2 在 rdcycle/rdtime/rdinstret 下的 collision vs ctrl 参考值

## docs/ 和 scripts/

- `docs/` 下早期、已过时的设计/首轮记录文档已删除
- `scripts/` 中当前只保留仍被 Makefile 直接依赖的 `gen_btb_stubs.py`
- 旧的 `run_train_probe_method2.sh` 已删除：它只是历史自动化脚本，不是当前主线构建/测试所必需

## 构建

```bash
make
```

## 说明

如果后续确认这批主线代码没有问题，建议下一步把：
- `timer_backend`
- `exp_probe_capabilities`
- `exp_l2_prime_probe`
- `exp_icache_target_states_pp`
- `exp_icache_target_states_pp_singleline_min`

迁到一个新的干净目录，其余辅助变体再按需要归档。
