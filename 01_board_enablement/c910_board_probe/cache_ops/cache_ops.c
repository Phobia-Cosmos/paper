// SPDX-License-Identifier: GPL-2.0
/*
 * cache_ops.ko - T-Head C910 cache instruction proxy for user space
 *
 * Executes privileged T-Head cache management instructions in S-mode
 * on behalf of user-space programs via /dev/cache_ops ioctl interface.
 *
 * Verified encodings (from objdump of xtheadcmo assembly):
 *   th.dcache.call     = 0x0010000b   th.dcache.ciall    = 0x0030000b
 *   th.dcache.iall     = 0x0020000b   th.dcache.cva  a0  = 0x0255000b
 *   th.dcache.iva  a0  = 0x0265000b   th.dcache.civa a0  = 0x0275000b
 *   th.dcache.cval1 a0 = 0x0245000b   th.dcache.cpa  a0  = 0x0295000b
 *   th.dcache.ipa  a0  = 0x02a5000b   th.dcache.cipa a0  = 0x02b5000b
 *   th.icache.iall     = 0x0100000b   th.icache.ialls    = 0x0110000b
 *   th.icache.iva  a0  = 0x0305000b   th.icache.ipa  a0  = 0x0385000b
 *   th.l2cache.call    = 0x0150000b   th.l2cache.ciall   = 0x0170000b
 *   th.l2cache.iall    = 0x0160000b
 */

#include <linux/module.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/mm.h>
#include <linux/highmem.h>
#include <linux/preempt.h>
#include <linux/irqflags.h>
#include <linux/capability.h>

#include "cache_ops.h"

#define CACHE_LINE_SIZE 64

static inline unsigned long cache_ops_align_addr(unsigned long addr)
{
	return addr & ~(CACHE_LINE_SIZE - 1UL);
}

static int cache_ops_copy_user_addr(unsigned long arg, unsigned long *addr)
{
	if (!arg)
		return -EINVAL;
	if (copy_from_user(addr, (void __user *)arg, sizeof(*addr)))
		return -EFAULT;
	return 0;
}

struct cache_ops_kmap {
	struct page *page;
	void *kva_base;
	unsigned long kva;
};

static int cache_ops_map_user_va(unsigned long uaddr, struct cache_ops_kmap *map)
{
	unsigned long page_addr = uaddr & PAGE_MASK;
	unsigned long offset = uaddr & ~PAGE_MASK;
	struct page *page = NULL;
	long pinned;

	if (!access_ok((void __user *)uaddr, 1))
		return -EFAULT;

	pinned = get_user_pages_fast(page_addr, 1, 0, &page);
	if (pinned != 1)
		return -EFAULT;

	map->page = page;
	map->kva_base = kmap_local_page(page);
	map->kva = (unsigned long)map->kva_base + offset;
	return 0;
}

static void cache_ops_unmap_user_va(struct cache_ops_kmap *map)
{
	if (!map || !map->page)
		return;

	kunmap_local(map->kva_base);
	put_page(map->page);
	map->page = NULL;
	map->kva_base = NULL;
	map->kva = 0;
}

static int cache_ops_validate_pa(unsigned long addr)
{
	unsigned long pfn = addr >> PAGE_SHIFT;

	if (!pfn_valid(pfn))
		return -EINVAL;
	return 0;
}

/* D-Cache global (no operand) */
static inline void thead_dcache_call(void)
{
	asm volatile(".word 0x0010000b" ::: "memory");
}

static inline void thead_dcache_iall(void)
{
	asm volatile(".word 0x0020000b" ::: "memory");
}

static inline void thead_dcache_ciall(void)
{
	asm volatile(".word 0x0030000b" ::: "memory");
}

/* D-Cache VA-based (operand in a0=x10) */
static inline void thead_dcache_cva(unsigned long va)
{
	register unsigned long a0 asm("a0") = va;
	asm volatile(".word 0x0255000b" : : "r"(a0) : "memory");
}

static inline void thead_dcache_iva(unsigned long va)
{
	register unsigned long a0 asm("a0") = va;
	asm volatile(".word 0x0265000b" : : "r"(a0) : "memory");
}

static inline void thead_dcache_civa(unsigned long va)
{
	register unsigned long a0 asm("a0") = va;
	asm volatile(".word 0x0275000b" : : "r"(a0) : "memory");
}

static inline void thead_dcache_cval1(unsigned long va)
{
	register unsigned long a0 asm("a0") = va;
	asm volatile(".word 0x0245000b" : : "r"(a0) : "memory");
}

/* D-Cache PA-based (operand in a0=x10) */
static inline void thead_dcache_cpa(unsigned long pa)
{
	register unsigned long a0 asm("a0") = pa;
	asm volatile(".word 0x0295000b" : : "r"(a0) : "memory");
}

static inline void thead_dcache_ipa(unsigned long pa)
{
	register unsigned long a0 asm("a0") = pa;
	asm volatile(".word 0x02a5000b" : : "r"(a0) : "memory");
}

static inline void thead_dcache_cipa(unsigned long pa)
{
	register unsigned long a0 asm("a0") = pa;
	asm volatile(".word 0x02b5000b" : : "r"(a0) : "memory");
}

/* I-Cache */
static inline void thead_icache_iall(void)
{
	asm volatile(".word 0x0100000b" ::: "memory");
}

static inline void thead_icache_ialls(void)
{
	asm volatile(".word 0x0110000b" ::: "memory");
}

static inline void thead_icache_iva(unsigned long va)
{
	register unsigned long a0 asm("a0") = va;
	asm volatile(".word 0x0305000b" : : "r"(a0) : "memory");
}

static inline void thead_icache_ipa(unsigned long pa)
{
	register unsigned long a0 asm("a0") = pa;
	asm volatile(".word 0x0385000b" : : "r"(a0) : "memory");
}

/* L2 Cache */
static inline void thead_l2cache_call(void)
{
	asm volatile(".word 0x0150000b" ::: "memory");
}

static inline void thead_l2cache_iall(void)
{
	asm volatile(".word 0x0160000b" ::: "memory");
}

static inline void thead_l2cache_ciall(void)
{
	asm volatile(".word 0x0170000b" ::: "memory");
}

static inline unsigned long long thead_rdcycle(void)
{
	unsigned long long val;
	asm volatile("rdcycle %0" : "=r"(val));
	return val;
}

static inline unsigned long long thead_rdinstret(void)
{
	unsigned long long val;
	asm volatile("rdinstret %0" : "=r"(val));
	return val;
}

static long cache_ops_ioctl(struct file *filp, unsigned int cmd,
			    unsigned long arg)
{
	unsigned long addr;
	int ret;

	if (!capable(CAP_SYS_ADMIN))
		return -EPERM;

	switch (cmd) {
	/* D-Cache global */
	case CACHE_OP_DCACHE_CALL:
		/* Safe: only writes back dirty lines, no invalidation */
		thead_dcache_call();
		break;
	case CACHE_OP_DCACHE_IALL:
		/*
		 * DANGEROUS: invalidates all D-Cache WITHOUT writeback.
		 * Dirty kernel data will be lost, causing corruption.
		 * We do CALL first to write back, then IALL to invalidate.
		 */
		/*
		 * preempt_disable: 禁止当前任务被调度切走，保证操作连续发生在同一 CPU 上。
		 * local_irq_disable: 关本地中断，避免中断上下文打断关键序列。
		 * 这里用于“全局 cache 维护”这种强时序敏感窗口。
		 */
		preempt_disable();
		local_irq_disable();
		thead_dcache_call();
		thead_dcache_iall();
		local_irq_enable();
		preempt_enable();
		break;
	case CACHE_OP_DCACHE_CIALL:
		/* Writes back dirty lines then invalidates - relatively safe */
		preempt_disable();
		thead_dcache_ciall();
		preempt_enable();
		break;

	/* D-Cache VA-based operations */
	case CACHE_OP_DCACHE_CVA:
	case CACHE_OP_DCACHE_IVA:
	case CACHE_OP_DCACHE_CIVA:
	case CACHE_OP_DCACHE_CVAL1:
	{
		struct cache_ops_kmap map = { 0 };

		/*
		 * ioctl 传入的是用户态指针地址本身，先 copy_from_user 安全取参；
		 * cache 指令按 cache line 生效，所以先按 64B 对齐。
		 * map_user_va 会 pin 用户页并临时映射到内核可访问 VA（kmap），
		 * 最终对 map.kva 执行 VA 类 cache 指令（不是直接 PA 转换路径）。
		 */
		ret = cache_ops_copy_user_addr(arg, &addr);
		if (ret)
			return ret;
		addr = cache_ops_align_addr(addr);
		ret = cache_ops_map_user_va(addr, &map);
		if (ret)
			return ret;
		preempt_disable();
		switch (cmd) {
		case CACHE_OP_DCACHE_CVA:
			thead_dcache_cva(map.kva);
			break;
		case CACHE_OP_DCACHE_IVA:
			thead_dcache_iva(map.kva);
			break;
		case CACHE_OP_DCACHE_CIVA:
			thead_dcache_civa(map.kva);
			break;
		case CACHE_OP_DCACHE_CVAL1:
			thead_dcache_cval1(map.kva);
			break;
		default:
			break;
		}
		preempt_enable();
		cache_ops_unmap_user_va(&map);
		break;
	}

	/* D-Cache PA-based operations */
	case CACHE_OP_DCACHE_CPA:
	case CACHE_OP_DCACHE_IPA:
	case CACHE_OP_DCACHE_CIPA:
		ret = cache_ops_copy_user_addr(arg, &addr);
		if (ret)
			return ret;
		addr = cache_ops_align_addr(addr);
		ret = cache_ops_validate_pa(addr);
		if (ret)
			return ret;
		preempt_disable();
		switch (cmd) {
		case CACHE_OP_DCACHE_CPA:
			thead_dcache_cpa(addr);
			break;
		case CACHE_OP_DCACHE_IPA:
			thead_dcache_ipa(addr);
			break;
		case CACHE_OP_DCACHE_CIPA:
			thead_dcache_cipa(addr);
			break;
		default:
			break;
		}
		preempt_enable();
		break;

	/* I-Cache VA/PA operations */
	case CACHE_OP_ICACHE_IVA:
	case CACHE_OP_ICACHE_IPA:
	{
		struct cache_ops_kmap map = { 0 };

		ret = cache_ops_copy_user_addr(arg, &addr);
		if (ret)
			return ret;
		addr = cache_ops_align_addr(addr);
		if (cmd == CACHE_OP_ICACHE_IVA) {
			ret = cache_ops_map_user_va(addr, &map);
			if (ret)
				return ret;
			preempt_disable();
			thead_icache_iva(map.kva);
			preempt_enable();
			cache_ops_unmap_user_va(&map);
		} else {
			ret = cache_ops_validate_pa(addr);
			if (ret)
				return ret;
			preempt_disable();
			thead_icache_ipa(addr);
			preempt_enable();
		}
		break;
	}

	/* I-Cache */
	case CACHE_OP_ICACHE_IALL:
		thead_icache_iall();
		break;
	case CACHE_OP_ICACHE_IALLS:
		thead_icache_ialls();
		break;

	/* L2 Cache */
	case CACHE_OP_L2CACHE_CALL:
		thead_l2cache_call();
		break;
	case CACHE_OP_L2CACHE_IALL:
		return -EOPNOTSUPP;
	case CACHE_OP_L2CACHE_CIALL:
		return -EOPNOTSUPP;

	case CACHE_OP_ENABLE_UCME:
		return -EOPNOTSUPP;

	case CACHE_OP_RDCYCLE:
	{
		unsigned long long val;

		if (!arg)
			return -EINVAL;
		val = thead_rdcycle();
		if (copy_to_user((void __user *)arg, &val, sizeof(val)))
			return -EFAULT;
		break;
	}
	case CACHE_OP_RDINSTRET:
	{
		unsigned long long val;

		if (!arg)
			return -EINVAL;
		val = thead_rdinstret();
		if (copy_to_user((void __user *)arg, &val, sizeof(val)))
			return -EFAULT;
		break;
	}

	default:
		return -ENOTTY;
	}
	return 0;
}

static int cache_ops_open(struct inode *inode, struct file *filp)
{
	return 0;
}

static int cache_ops_release(struct inode *inode, struct file *filp)
{
	return 0;
}

/* file_operations 可按需实现 read/write/mmap/poll/ioctl 等，这里仅保留最小控制面。 */
static const struct file_operations cache_ops_fops = {
	.owner          = THIS_MODULE,
	.unlocked_ioctl = cache_ops_ioctl,
	.open           = cache_ops_open,
	.release        = cache_ops_release,
};

/*
 * misc 设备注册后生成 /dev/cache_ops：
 * mode 是节点权限位（如 0600/0644），决定谁可打开并发起 ioctl。
 */
static struct miscdevice cache_ops_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name  = "cache_ops",
	.fops  = &cache_ops_fops,
	.mode  = 0600,
};

static int __init cache_ops_init(void)
{
	/*
	 * misc_register 负责创建设备节点并挂接 fops；它本身不执行寄存器读写。
	 * 真正的 CSR/缓存操作由 cache_ops_ioctl 中各命令路径完成。
	 */
	int ret = misc_register(&cache_ops_dev);
	if (ret)
		pr_err("cache_ops: failed to register: %d\n", ret);
	else
		pr_info("cache_ops: /dev/cache_ops ready (T-Head C910)\n");
	return ret;
}

static void __exit cache_ops_exit(void)
{
	misc_deregister(&cache_ops_dev);
	pr_info("cache_ops: unregistered\n");
}

module_init(cache_ops_init);
module_exit(cache_ops_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("RISC-V uarch security research");
MODULE_DESCRIPTION("T-Head C910 cache instruction proxy for user space");
