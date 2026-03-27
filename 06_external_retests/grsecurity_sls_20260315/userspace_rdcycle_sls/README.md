# userspace rdcycle + perf+mmap 版 SLS 复测

这个目录实现的是 **纠正后的** C910 / TH1520 SLS 复测方法。

## 为什么要单独重做

之前那次 `rdcycle` 复测把 `rdcycle` 直接放进了 kernel module 里读，结果全是 0。  
这和我们在 phantom / spectre 里验证通过的方法不是一回事。

当前板子上，`rdcycle` 想在 U 态正常“走字”，需要满足：

1. 同一个用户进程里 `perf_event_open(PERF_COUNT_HW_CPU_CYCLES)`
2. 同一个用户进程里 `mmap(perf user page)`
3. `ioctl(PERF_EVENT_IOC_ENABLE)`
4. 随后仍在**这个进程里**执行 `rdcycle`

也就是说：

> “perf 打开计数器”和“rdcycle 读 cycle”必须在同一个用户态进程里闭环完成。

kernel module 里直接读 `rdcycle`，并不等价于上面这条路径，所以之前全 0 的结果不能拿来当作 phantom 式 rdcycle 复测结果。

## 这个程序测什么

这个程序把 `/home/undefined/Desktop/own/grsecurity/experiments/c910_article_kernel` 的核心逻辑搬到用户态，并保持实验意图不变：

- `victim_forward_jump`
- `victim_backward_jump`
- `victim_forward_jalr`
- `victim_backward_jalr`

这四个 victim 都在**架构上不会执行的死路径**上放一条：

```asm
ld t0, 0(a0)
```

如果存在 SLS / straight-line style transient execute，那么这条死路径 load 可能把 `a0` 指向的 cache line 带热。  
我们随后再去测量 `target` 与 `control` 的 load 延迟差异。

## 观测通道

这里用的是 **D-cache 命中延迟**：

1. 先把 `target` 和 `control` 都从 D-cache 里刷掉；
2. 执行 victim；
3. 再分别测量 `load(target)` 和 `load(control)` 的 `rdcycle` 开销；
4. 如果 `target` 稳定更快，说明死路径 load 有可能真的发出过。

## 为什么这版是有效的

因为：

- 计时基准已经改成和 phantom 一样的 **perf+mmap+rdcycle 同进程路径**
- 正控和死路径实验都在同一用户进程完成
- 不再依赖 kernel module 内部的 counter 状态

## 输出结构

程序会输出：

1. `rdcycle` / `perf read` 自检
2. hot/cold calibration
3. 正控结果
4. 4 组 victim × (with / without flush-like) 结果
5. 一个 BTB flush-like 可行性附加测试

## 运行

```bash
make
./exp_userspace_sls_rdcycle
```

可调参数：

```bash
./exp_userspace_sls_rdcycle --calib 2000 --trials 3000 --rounds 5 --btb-probe-reps 1024
```
