# 03. kernel address `K` 暴露给用户态的程序草案与结论汇总（2026-03-18）

## 这份文档的目的

你要求我先做两件事：

1. **把程序先写出来**
2. **把我们前面已经确认过的内容先总结出来**

并且明确说了：

> **先不用放到开发板测试**，因为开发板当前没电。

所以这份文档记录的是：

- 当前已经写好的程序骨架
- 我们此前通过 `ssh hotspot-riscv` 已确认的板子信息
- 这些信息对后续实验设计意味着什么

---

## 我们已经确认过的板子事实

这些信息是在 **2026-03-18** 通过 `ssh hotspot-riscv` 确认到的：

### 1. 架构与页表模式

- 板子：`revyos-meles`
- 内核：`Linux 6.6.119-th1520`
- 架构：`riscv64`
- MMU：`sv39`

这意味着：

- 用户态和内核态分别占据 **Sv39 的低半区 / 高半区**
- 用户态可用 VA 上界对应 `TASK_SIZE = 0x4000000000`（256 GiB）
- 内核高半区起点对应 `KERN_VIRT_START = 0xffffffc000000000`

### 2. 关键内核配置

- `CONFIG_STRICT_KERNEL_RWX=y`
- `CONFIG_STRICT_MODULE_RWX=y`
- `CONFIG_RANDOMIZE_BASE` 未开启

这意味着：

- 内核/模块代码默认是严格 RWX 分离的
- 如果要做这个实验，更适合：
  - 使用“已经是可执行页”的 stub
  - 只改 PTE 权限位
  - 尽量避免在运行时对 `.text` 页做写入

### 3. 运行内核的实际高地址示例

从 `System.map-6.6.119-th1520` 看到：

- `_stext = 0xffffffff80002000`
- `_text  = 0xffffffff80002000`
- `_etext = 0xffffffff80a50b4c`
- `__start_rodata = 0xffffffff81000000`
- `_end   = 0xffffffff8222a000`

所以：

- 这块板子的核心 kernel text 确实在高半区
- 一个“kernel address `K`”在数值上就是这种 `0xffffffff...` / `0xffffffc...` 范围的虚拟地址

### 4. 用户态直接访问 kernel address 的现象

我们之前已经在 `hotspot-riscv` 上跑过一个用户态小探针：

- 直接 `read` `0xffffffff80002000`
- 直接 `exec` `0xffffffff80002000`
- 以及直接访问 `0xffffffc000000000`

用户态可见结果都是：

- `SIGSEGV`
- `si_code = SEGV_MAPERR`

所以从**当前普通用户态**看：

> **kernel VA 现在不能直接被用户态读/执行**

注意：  
这里的 `SEGV_MAPERR` 只是**用户态看到的 fault 分类**，不一定能机械等同为“底层完全没有 kernel mapping”；但对实验设计来说，重要结论已经足够：

> 现状下，普通用户态不能直接用这些高地址。

### 5. kernel module 的可行性

我们还确认了：

- 板子上有匹配的头文件：`/usr/src/linux-headers-6.6-th1520`
- 其 `UTS_RELEASE` 正是 `6.6.119-th1520`
- 一个最小 hello module 可以：
  - 成功构建
  - 成功 `insmod`
  - 成功 `rmmod`

所以结论是：

> **在 `hotspot-riscv` 上做一个自定义 kernel module 实验是可行的。**

---

## “kernel addr K 改 PTE 让 user 可访问”到底是什么意思

它的本质不是：

- “把 kernel page 重新搬到 user 空间”

而是：

- **保留同一个高地址 `K`**
- 修改覆盖该页的页表项权限位
- 让用户态对这个地址的 load / instruction fetch 不再被硬件立刻拒绝

在 RISC-V 上，最关键的位就是：

- `_PAGE_USER`
- `_PAGE_READ`
- `_PAGE_EXEC`

也就是：

> 把原本“kernel only”的一个 kernel executable page，变成“高地址不变，但 U-mode 也能碰到”的页。

---

## kernel addr 和 user addr 的区别

### user addr

- 属于某个用户进程自己的虚拟地址空间
- 一般位于 Sv39 的低半区
- 普通 `mmap` / `malloc` / stack / libc / vdso 都在这里

在这块板子上，我们看到 `/proc/self/maps` 的用户映射都落在：

- `0x0000000000000000` 到 `0x0000003fffffffff` 之内

### kernel addr

- 属于内核高半区映射
- 内核 text / rodata / data / vmalloc / module text 都在这里
- 数值上一般是：
  - `0xffffffc...`
  - `0xffffffff...`

### 最关键的区别

不是“看起来高还是低”这么简单，而是：

- **user addr**：正常情况下是给 U-mode 用的
- **kernel addr**：正常情况下是给 S-mode/kernel 用的

所以“能不能访问”的核心不在于数值本身，而在于：

- 页表有没有映射
- 权限位是不是允许当前特权级访问

---

## 当前我已经写好的程序

新目录：

- `01_board_enablement/c910_board_probe/kaddr_user_expose/`

其中包括：

### 1. `kaddr_user_expose.c`

内核模块，做这些事：

- 生成一个**单独的 4 KiB kernel executable page**
- 页内内容固定为：
  - `1023 × nop`
  - `1 × ret`
- 提供 `/proc/kaddr_user_expose`
  - 读取它可以看到 `stub_addr`
  - 向它写 `1` / `0` 可以切换是否给该页加 `_PAGE_USER`

### 2. `user_probe_kaddr.c`

用户态探针，做这些事：

- 读取 `/proc/kaddr_user_expose` 或手工输入地址
- 尝试：
  - `read K`
  - `exec K`
- 捕获：
  - `SIGSEGV`
  - `SEGV_MAPERR`
  - `SEGV_ACCERR`

### 3. `README.md`

说明：

- 为什么这样设计
- 后面板子恢复供电后怎么编译/加载/验证
- 有哪些风险和注意事项

---

## 为什么我这次把 stub 设计成“整页 nop + ret”

这是为了尽量接近你讨论里的：

> “kernel module which contains nops followed by a return instruction”

同时避免一个常见问题：

> 如果直接拿普通模块函数地址当 `K`，那一整页里可能还有别的函数和代码。

所以这次我做成了：

- 页对齐
- 整页只有 nop 和 ret

这样一旦后面你打开 `_PAGE_USER`，暴露出来的就是一页非常纯净的“可取指目标页”。

---

## 这套程序后面能验证什么

等板子恢复供电以后，这套程序可以直接验证：

### 阶段 1：当前基线

还没打开 `_PAGE_USER` 时：

- `read K` 应该 fault
- `exec K` 应该 fault

### 阶段 2：改 PTE 后

打开 `_PAGE_USER` 后：

- 用户态直接 `read K`
- 用户态直接 `call K`

如果成功，就说明：

> **同一个高地址 kernel VA `K`，确实可以通过改 PTE 权限变成用户态可达。**

这一步一旦成立，后面你才能更自然地继续往论文那条路推进：

- 不直接架构性跳到 `K`
- 只让预测器 transiently fetch `K`
- 再观察 I-cache 痕迹

---

## 还要记住的一个关键区别

即使以后 `_PAGE_USER` 打开后，用户态可以**直接** load/jump 到这个高地址 `K`，也仍然要区分：

### A. 用户态自己直接访问 K

这主要取决于：

- 硬件页表
- PTE 权限位

### B. 把 K 当“用户缓冲区”传给内核 syscall

这还会额外经过：

- `access_ok()`
- `TASK_SIZE`
- `copy_from_user()` / `copy_to_user()` 这些 Linux 语义

所以：

> **“direct user CPU access 可达” ≠ “Linux 会把这个 high-half 地址当成正常 user pointer”**

这也是为什么我在程序和 README 里都反复把它叫做：

> **direct user access to K**

而不是笼统地叫“普通用户地址”。

---

## 下一步（等板子有电后）

按最保守的顺序建议是：

1. 在 `hotspot-riscv` 上编译 `kaddr_user_expose/`
2. 加载模块，确认 `/proc/kaddr_user_expose`
3. 不开 `_PAGE_USER` 时先跑 `user_probe_kaddr`
4. 打开 `_PAGE_USER`
5. 再跑一遍 `user_probe_kaddr`
6. 记录：
   - `read K`
   - `exec K`
   - fault 类型变化

如果你愿意，等你的开发板恢复供电后，我可以直接继续陪你把这套程序上板、编译、调试并补实验记录。
