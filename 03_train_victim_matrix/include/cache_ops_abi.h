#ifndef REVERSE_ANALYSIS_CACHE_OPS_ABI_H
#define REVERSE_ANALYSIS_CACHE_OPS_ABI_H

#include <linux/ioctl.h>

/*
 * `_IO(type, nr)` is the standard Linux ioctl encoding macro.
 * After preprocessing it becomes an integer request code passed to
 * `ioctl(fd, request, arg)`. The kernel driver decodes that integer back into:
 *   - type / magic: one-byte namespace for this driver (`'C'` here)
 *   - nr          : command number inside that namespace (`3`, `30`, ...)
 *   - direction   : no payload for `_IO`
 *   - size        : zero for `_IO`
 *
 * Why `'C'`:
 *   It is just the cache-ops driver's private ioctl namespace so it does not
 *   collide with unrelated device ioctls.
 *
 * Why `3` and `30`:
 *   They are the command IDs chosen by the cache-ops kernel module ABI.
 *   In this project we only need two of them:
 *     - `3`  -> D-cache CIALL
 *     - `12` -> D-cache CIVA (VA-based clean+invalidate one line)
 *     - `30` -> I-cache IALL
 */
#define CACHE_OPS_IOC_MAGIC 'C'
#define CACHE_OP_DCACHE_CIALL _IO(CACHE_OPS_IOC_MAGIC, 3)
#define CACHE_OP_DCACHE_CIVA  _IOW(CACHE_OPS_IOC_MAGIC, 12, unsigned long)
#define CACHE_OP_ICACHE_IALL  _IO(CACHE_OPS_IOC_MAGIC, 30)

#endif
