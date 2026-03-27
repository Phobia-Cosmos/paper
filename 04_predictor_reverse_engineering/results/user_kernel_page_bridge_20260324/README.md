# user->kernel direct-map page bridge test (2026-03-24)

## 结论先说

- **当前仓库原始版本（只有 `demo_va_same_pa.c` 的设计提示、没有 bridge 内核模块）不能完成这个实验。**
- **补上 `paper_user_kernel_page_bridge.ko` 之后，可以完成下面这条链路：**
  - user 分配并映射页面；
  - kernel 通过 ioctl pin 住该 user page；
  - kernel 返回该页的 **PFN / 物理地址 / kernel direct-map alias**；
  - kernel 通过这个 alias 写该页；
  - user 立刻读自己的 alias，能看到写入已经生效。
- **功能性效果已经明确达成。**
- **但如果把“probe”严格理解成“纯 timing 上能明显把 kernel touch 和普通噪声分开”，当前这个不依赖 cache.ko、仅靠 32 MiB eviction buffer 的用户态 load-timing 版本，分离度仍然偏弱。**

## 本次板端环境

- 板子：`lab-riscv`
- 内核：`Linux revyos-meles 6.6.119-th1520 #2025.12.24.18.43+2a44b04d6`
- `perf_event_paranoid = 2`
- `perf_user_access = 1`
- `/dev/cache_ops`：`crw-rw-rw-`
- 新设备 `/dev/paper_user_kernel_page_bridge`：`crw-rw-rw-`

## 实验代码位置

### 新增/修改的关键代码

- 用户态 ABI 头：
  - `/home/undefined/Desktop/paper/paper_user_kernel_page_bridge.h`
- 用户态 demo：
  - `/home/undefined/Desktop/paper/04_predictor_reverse_engineering/src/demo_va_same_pa.c`
- 用户态构建规则：
  - `/home/undefined/Desktop/paper/04_predictor_reverse_engineering/Makefile`
- 新增内核模块：
  - `/home/undefined/Desktop/paper/04_predictor_reverse_engineering/kernel/user_kernel_page_bridge/Makefile`
  - `/home/undefined/Desktop/paper/04_predictor_reverse_engineering/kernel/user_kernel_page_bridge/paper_user_kernel_page_bridge.c`
- 依赖的共享 helper：
  - `/home/undefined/Desktop/paper/paper_runtime_helpers.h`
  - `/home/undefined/Desktop/paper/timer_backend.h`
  - `/home/undefined/Desktop/paper/timer_backend.c`

## 实际观测到的关键结果

### 1. user page -> kernel direct map alias 查询成功

来自 `QUERY_USER_PAGE`：

- `pfn = 0x157478`
- `phys = 0x157478000`
- `kernel_alias = 0xffffffd957278000`
- 用板子的已知公式计算：
  - `phys + va_pa_offset = 0xffffffd957278000`
- **完全一致**

这说明：

- 内核确实拿到了这张 user page 对应的物理页；
- 返回的 `kernel_alias` 确实就是这张页在当前板子上的 **direct-map alias**。

### 2. kernel 通过 normal ioctl/syscall 路径修改这张页成功

实验里让内核把 offset `384` 处改成 `0xcc`，随后用户态看到：

- `before kernel touch: va1[384]=0x11 va2[384]=0x11`
- `after kernel touch : va1[384]=0xcc va2[384]=0xcc`

这说明：

- kernel 对 direct-map alias 的写入，已经真实落到了 user 的那张 backing page；
- user 侧两个 alias 都立刻看到了结果；
- 所以“**user page -> phys -> kernel direct map -> kernel write -> user read/probe**”这条路径，**功能上是成立的**。

### 3. 用户态 timing probe（rdcycle）结果

本次 demo 里额外做了一个**不依赖 cache.ko** 的简化 timing probe：

- timer backend: `rdcycle`
- `ticks_per_sec = 1848000000`
- rounds = `128`
- eviction buffer = `32 MiB`

结果：

- `cold first-load`: `min=61 med=61 p90=889 max=1183 mean=218.88 ticks`
- `hot second-load`: `min=61 med=61 p90=72 max=309 mean=82.70 ticks`
- `after kernel touch`: `min=74 med=96 p90=96 max=531 mean=98.49 ticks`

解释：

- **纯功能角度**：kernel touch 之后，user 读到的字节值已经正确变化，这部分没有问题；
- **纯 timing 角度**：当前这套“eviction buffer + 单字节 load 延迟”的 probe，没有形成特别漂亮、特别稳定的 hit/miss 分界；
- 所以如果你的目标是“把它直接当作一个干净的 timing channel”，当前版本还需要继续调优；
- 但如果目标是“验证 direct-map 别名存在，且 kernel 能通过普通 ioctl 路径改这张 user page”，那已经验证成功。

## 运行命令（本次实际执行）

### 板端编译用户态 demo

```bash
cd ~/paper/04_predictor_reverse_engineering
make /home/debian/paper/04_predictor_reverse_engineering/bin/demo_va_same_pa
```

### 板端编译内核模块

```bash
cd ~/paper/04_predictor_reverse_engineering/kernel/user_kernel_page_bridge
make KDIR=/usr/src/linux-headers-6.6-th1520
```

### 板端加载模块并运行实验

```bash
cd ~/paper/04_predictor_reverse_engineering/kernel/user_kernel_page_bridge
sudo insmod ./paper_user_kernel_page_bridge.ko
cd ~/paper/04_predictor_reverse_engineering
./bin/demo_va_same_pa kernel
```

## 原始输出

- 原始板端输出保存在：
  - `/home/undefined/Desktop/paper/04_predictor_reverse_engineering/results/user_kernel_page_bridge_20260324/demo_run_raw.txt`

## 我对“是否真正达到了效果”的判断

分成两层看：

1. **如果你要的是地址空间桥接本身**：
   - **达到了。**
   - 我们已经拿到了 PFN / PA / kernel direct-map alias，而且公式吻合；
   - kernel 通过 ioctl 写 direct-map alias 后，user 页内容立即改变。

2. **如果你要的是非常干净、可直接用于信道判别的用户态 timing probe**：
   - **暂时还不够理想。**
   - 当前不借助 cache.ko、只靠 eviction buffer 的 probe 分离度偏弱。
   - 下一步更合理的是：
     - 要么构造更针对该 cache set 的 eviction set；
     - 要么在“只用于初始化/失效控制”的前提下借助现有 `/dev/cache_ops` 做更强的预处理；
     - 要么改成统计多次 dependent access / miss counter，而不是只测单次 load。
