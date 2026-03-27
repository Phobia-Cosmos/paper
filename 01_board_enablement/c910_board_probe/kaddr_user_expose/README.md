# kaddr_user_expose

> **状态**：已写代码，**尚未在开发板上执行测试**。  
> 当前目的不是立即跑实验，而是把“kernel address `K` 通过改 PTE 变成 user 可访问”的最小程序框架先准备好。

## 这个目录里的东西

- `kaddr_user_expose.c`
  - 内核模块
  - 构造一个**专用的 4 KiB 可执行 kernel page**
  - 页内容是：
    - `1023 × nop`
    - `1 × ret`
  - 通过 `/proc/kaddr_user_expose` 切换该页 leaf PTE 的 `_PAGE_USER`

- `user_probe_kaddr.c`
  - 用户态探针
  - 给定地址 `K` 后，尝试：
    - `read K`
    - `exec K`
  - 捕获并打印 `SIGSEGV` / `si_code`

## 设计要点

### 1. 为什么不用“普通模块函数地址”直接做 K？

可以，但不够干净。  
模块函数和其他代码可能落在同一个 4 KiB 页里；一旦我们对那一页加 `_PAGE_USER`，就会顺带暴露别的模块代码。

这里改成了：

- 用内联汇编单独生成一个**整页** `.ax` section
- 页对齐
- 恰好 4096 字节
- 只包含 nop 和 ret

这样 `K` 对应的就是一个更“纯”的内核指令页。

### 2. 这里改的到底是什么？

对 RISC-V PTE 而言，核心权限位包括：

- `_PAGE_READ`
- `_PAGE_WRITE`
- `_PAGE_EXEC`
- `_PAGE_USER`

这个模块的关键动作是：

- 找到 `K` 所在页的 leaf PTE
- 在保持 `R/X` 的前提下，**额外加上 `_PAGE_USER`**
- 然后 `flush_tlb_kernel_range()`

这样做的意图是让 **同一个高地址 `K`** 能被用户态直接 load / fetch。

### 3. 为什么这里只说“direct user CPU access”？

因为要区分两件事：

1. **用户态自己直接把 `K` 当指针去 load/jump**
   - 这主要看硬件 page-table 权限

2. **把 `K` 当作 syscall 的用户缓冲区传给内核**
   - 这还会经过 Linux 的 `access_ok()` / `TASK_SIZE` 检查

即使硬件上 `K` 因 `_PAGE_USER` 而可达，  
**Linux 的 uaccess helper 仍可能因为 `K` 处于 high-half 而拒绝把它当“合法用户指针”**。

所以这个实验主要服务于：

- “用户态能不能直接读/跳到这个 kernel VA”

而不是：

- “内核会不会把这个 high-half 地址当正常 user buffer”

## 预期实验流程（以后上板时再跑）

### 构建

```bash
cd 01_board_enablement/c910_board_probe/kaddr_user_expose
make
```

默认模块构建目录：

```bash
KDIR=/usr/src/linux-headers-6.6-th1520
```

### 加载模块

```bash
sudo insmod kaddr_user_expose.ko
cat /proc/kaddr_user_expose
```

会看到类似：

```text
stub_addr=0xffffffff...
stub_page=0xffffffff...
exposed_to_user=0
...
```

### 先测“未暴露”

```bash
./user_probe_kaddr --proc /proc/kaddr_user_expose
```

预期：

- `read K` fault
- `exec K` fault

### 打开 `_PAGE_USER`

```bash
echo 1 | sudo tee /proc/kaddr_user_expose
cat /proc/kaddr_user_expose
```

### 再测“已暴露”

```bash
./user_probe_kaddr --proc /proc/kaddr_user_expose
```

如果这套思路在板上成立，预期会更接近：

- `read K` 成功或至少 fault 类型发生变化
- `exec K` 能进入这页并 `ret` 回来

### 恢复

```bash
echo 0 | sudo tee /proc/kaddr_user_expose
sudo rmmod kaddr_user_expose
```

## 风险提示

- 这是**改内核页表权限**的实验，只适合隔离板子。
- 该页是 kernel mapping；如果上层页表是共享的，那么这个暴露动作可能对**所有用户进程**可见。
- 当前仓库中的实现还没有在板上做真实运行验证，因此：
  - 可能需要根据实际 6.6.119-th1520 内核导出的 API 做微调
  - `SIGSEGV` 的 `si_code` 也可能和“纯硬件直觉”不完全一致

## 和我们前面讨论的关系

这个目录对应的不是 Phantom P1 的完整攻击，而是它前面的一个必要问题：

> “能否让某个固定 kernel VA `K` 变成用户态可直接取指的目标？”

如果这一步成立，后面才有条件去考虑：

- 让预测器 transiently fetch `K`
- 再看 I-cache 痕迹
