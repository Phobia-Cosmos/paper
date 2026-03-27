#ifndef C910_SECURITY_LAB_CACHE_OPS_ABI_H
#define C910_SECURITY_LAB_CACHE_OPS_ABI_H

#include <linux/ioctl.h>

#define CACHE_OPS_IOC_MAGIC 'C'

/* Global D-cache operations */
#define CACHE_OP_DCACHE_CIALL _IO(CACHE_OPS_IOC_MAGIC, 3)

/* Global I-cache operations */
#define CACHE_OP_ICACHE_IALL  _IO(CACHE_OPS_IOC_MAGIC, 30)

#endif /* C910_SECURITY_LAB_CACHE_OPS_ABI_H */
