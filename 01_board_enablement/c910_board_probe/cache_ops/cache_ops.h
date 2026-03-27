#ifndef _CACHE_OPS_H
#define _CACHE_OPS_H

#include <linux/ioctl.h>

/*
 * ioctl 编码宏：
 * - _IO : 无参数命令
 * - _IOW: 用户态向内核写入参数
 * - _IOR: 内核向用户态返回数据
 * 内部统一编码了 magic、命令号、方向和数据大小，便于内核做合法性校验。
 */
#define CACHE_OPS_IOC_MAGIC 'C'

/* D-Cache: global operations (no address needed) */
#define CACHE_OP_DCACHE_CALL    _IO(CACHE_OPS_IOC_MAGIC, 1)   /* clean all */
#define CACHE_OP_DCACHE_IALL    _IO(CACHE_OPS_IOC_MAGIC, 2)   /* invalidate all */
#define CACHE_OP_DCACHE_CIALL   _IO(CACHE_OPS_IOC_MAGIC, 3)   /* clean + invalidate all */

/* D-Cache: VA-based operations (pass user VA as arg) */
#define CACHE_OP_DCACHE_CVA     _IOW(CACHE_OPS_IOC_MAGIC, 10, unsigned long)
#define CACHE_OP_DCACHE_IVA     _IOW(CACHE_OPS_IOC_MAGIC, 11, unsigned long)
#define CACHE_OP_DCACHE_CIVA    _IOW(CACHE_OPS_IOC_MAGIC, 12, unsigned long)
#define CACHE_OP_DCACHE_CVAL1   _IOW(CACHE_OPS_IOC_MAGIC, 13, unsigned long)

/* D-Cache: PA-based operations (pass phys addr as arg) */
#define CACHE_OP_DCACHE_CPA     _IOW(CACHE_OPS_IOC_MAGIC, 20, unsigned long)
#define CACHE_OP_DCACHE_IPA     _IOW(CACHE_OPS_IOC_MAGIC, 21, unsigned long)
#define CACHE_OP_DCACHE_CIPA    _IOW(CACHE_OPS_IOC_MAGIC, 22, unsigned long)

/* I-Cache operations */
#define CACHE_OP_ICACHE_IALL    _IO(CACHE_OPS_IOC_MAGIC, 30)
#define CACHE_OP_ICACHE_IALLS   _IO(CACHE_OPS_IOC_MAGIC, 31)
#define CACHE_OP_ICACHE_IVA     _IOW(CACHE_OPS_IOC_MAGIC, 32, unsigned long)
#define CACHE_OP_ICACHE_IPA     _IOW(CACHE_OPS_IOC_MAGIC, 33, unsigned long)

/* L2 Cache operations */
#define CACHE_OP_L2CACHE_CALL   _IO(CACHE_OPS_IOC_MAGIC, 40)
#define CACHE_OP_L2CACHE_IALL   _IO(CACHE_OPS_IOC_MAGIC, 41)
#define CACHE_OP_L2CACHE_CIALL  _IO(CACHE_OPS_IOC_MAGIC, 42)

/* Enable ucme via SBI (may not work on all firmware) */
#define CACHE_OP_ENABLE_UCME    _IO(CACHE_OPS_IOC_MAGIC, 50)

/* Cycle / instruction counters (S-mode read, copied to user) */
#define CACHE_OP_RDCYCLE        _IOR(CACHE_OPS_IOC_MAGIC, 60, unsigned long long)
#define CACHE_OP_RDINSTRET      _IOR(CACHE_OPS_IOC_MAGIC, 61, unsigned long long)

#endif /* _CACHE_OPS_H */
