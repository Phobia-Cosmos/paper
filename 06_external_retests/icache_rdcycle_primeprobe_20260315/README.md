# rdcycle I-cache Prime+Probe 风格重复测试

本目录保存对：

- `/home/debian/paper_stage02_current/bin/exp_icache_evset_pure`

的 `rdcycle` 重复复测结果。

## 运行参数

### 第一组

- `loops=300000`
- `max_evict=5`
- `flush_each_run=0`

文件：

- `run1.log` ~ `run5.log`

### 第二组

- `loops=1000000`
- `max_evict=5`
- `flush_each_run=0`

文件：

- `loops1m/run1.log` ~ `loops1m/run5.log`

## 汇总

- `summary.txt`

这个目录主要用于回答：

1. `rdcycle` 下 I-cache Prime+Probe 风格测量是否能跑；
2. 当前结果到底是稳定信号还是噪声边缘。
