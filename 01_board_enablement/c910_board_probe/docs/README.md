# Board Probe Docs

这里只保留当前仍建议阅读的缓存/内存子系统资料。

## 当前建议阅读顺序

1. `01_cache_enablement_summary_20260316.md`
2. `c910_memory_subsystem.md`
3. `c910_cache_complete_reference.md`
4. `cache_validation_summary.md`

## 已归档

以下文档已移到 `../archive/docs/`：

- `perf_event_detailed.md`
- `todo_answers.md`

## 新增实验记录

- `02_exec_mapping_permission_probe_20260318.md`  
  直接执行法区分 `unmapped` / `mapped but non-exec` / `mapped + exec`，作为 Phantom P1 前的情况 A 基线。

- `03_kernel_user_kaddr_expose_plan_20260318.md`  
  汇总 hotspot-riscv 上已确认的 kernel/user 地址结论，并给出“通过改 PTE 暴露 kernel address K”的程序草案。
