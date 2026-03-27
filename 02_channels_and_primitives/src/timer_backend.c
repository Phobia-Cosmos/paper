/*
 * 这份本地文件现在只保留一个兼容 shim，真正的简化版 backend 已移到：
 *   /home/undefined/Desktop/paper/timer_backend.c
 *   /home/undefined/Desktop/paper/timer_backend.h
 *
 * 同时直接回答原文件里的待办问题：
 * 1) 关于“后续不再使用 raw rdcycle/rdinstret，是否还需要 SIGILL/safe_probe？”
 *    当前主线结论是不需要。我们已经把实现改成：
 *      perf_event_open + mmap + enable -> 热路径直接 rdcycle/rdinstret。
 *    因此不再保留 raw CSR trap-safe 探测、sigsetjmp/siglongjmp 这些缓解逻辑。
 *
 * 2) 关于 sigaction(SIGILL, old, NULL) 的第三个参数：
 *    sigaction(signum, act, oldact) 里的第三个参数 oldact 是“把当前旧 handler 写回给调用者”的输出参数。
 *    传 NULL 的含义只是“这次恢复/安装时不再额外取回旧值”。
 *    如果 old 本身就是 SIG_DFL，那么恢复它以后就回到系统默认处理逻辑。
 *
 * 这样做的目的，是把主线实验真正依赖的 timer 路径收敛成一个更小、更清楚的实现，方便后续 review。
 */
#include "../../timer_backend.c"
