# C910 Board Probe

这个目录现在只保留**对当前研究主线仍然有直接作用**的板级基础内容，重点是：

1. `/dev/cache_ops` 内核模块
2. 缓存指令权限与编码验证
3. C910 缓存结构与内存子系统参考资料
4. 一个仍可阅读的基础 D-cache 结构测试程序

## 当前保留的关键文件

### 代码

- `cache_ops/`
  - `cache_ops.c`
  - `cache_ops.h`
  - `Makefile`
- `kaddr_user_expose/`
  - 一个“把 dedicated kernel executable page 的 `_PAGE_USER` 打开/恢复”的实验草案
  - 包含内核模块 + 用户态探针
- `cache_test.c`
  - 早期的 L1 D-cache 结构测试代码
  - 仍有阅读价值，但不是当前活跃实验主入口
- `test_cache_ops_module.c`
  - 验证 `/dev/cache_ops` ioctl 接口是否正常
- `test_permission_fixed.c`
  - 验证哪些缓存相关扩展指令在当前权限配置下可执行
- `verify_encoding.s`
  - T-Head 缓存指令编码验证
- `ucme_info.sh`
  - 与用户态缓存维护权限相关的辅助说明

### 文档

- `docs/01_cache_enablement_summary_20260316.md`
  - 当前推荐的总入口
- `docs/c910_memory_subsystem.md`
  - C910 缓存/预测器总体结构
- `docs/c910_cache_complete_reference.md`
  - 详细缓存参考
- `docs/cache_validation_summary.md`
  - 早期板级验证结论（已标注历史性）

## 已归档的内容

以下内容已移到 `archive/`，原因是：

- 与当前 Phantom 主线关联较弱；
- 或已经被后续 `02/03/05/06` 阶段的代码和文档替代；
- 或仍停留在早期草稿/板级摸底阶段。

已归档到 `../archive/c910_board_probe_legacy_20260316/`：

- `cache_sidechannel/`
- `perf_test.c`
- `pmu.c`
- `pmu.h`
- `pmu_profiler.c`
- `ret_chain.c`
- `docs/perf_event_detailed.md`
- `docs/todo_answers.md`

## 关于计时方式

这里最容易过时的是“板级摸底代码里的计时方式”。

当前统一原则：

- **活跃实验代码**：使用 `perf+mmap+rdcycle`
- **这里只保留 cache_ops / 权限 / 结构参考**
- **早期需要 `rdtime` 或 `perf read` 补救的板级小程序，尽量归档而不是继续扩展**

也就是说：

> 这个目录不再承担“最新计时框架”的角色；  
> 新的计时路径统一在 `02_channels_and_primitives/` 等后续阶段维护。

## 编译

```bash
cd 01_board_enablement/c910_board_probe
make
make module
```

## 你现在最该看的顺序

1. `docs/01_cache_enablement_summary_20260316.md`
2. `cache_ops/README.md`
3. `test_cache_ops_module.c`
4. `test_permission_fixed.c`
5. `docs/c910_memory_subsystem.md`
