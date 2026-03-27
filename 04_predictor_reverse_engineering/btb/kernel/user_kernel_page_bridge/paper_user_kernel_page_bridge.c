// SPDX-License-Identifier: GPL-2.0
/*
 * paper_user_kernel_page_bridge.ko
 *
 * Research-only bridge for the following path:
 *   user VA -> pin/fault page in kernel -> expose PFN/PA/direct-map alias
 *   -> optionally touch the page from kernel -> return to user for probing.
 *
 * This is intentionally minimal and only supports a single base page per ioctl.
 */

#include <linux/fs.h>
#include <linux/highmem.h>
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/uaccess.h>

#include "../../../paper_user_kernel_page_bridge.h"

#define PAPER_UKPB_CACHELINE_BYTES 64u

struct ukpb_page_ctx {
	struct page *page;
	void *direct_map_base;
	void *temp_map_base;
	void *access_base;
	unsigned long page_off;
	unsigned long span_bytes;
};

static void ukpb_req_zero_outputs(struct paper_ukpb_req *req)
{
	req->phys_addr = 0;
	req->kernel_alias_va = 0;
	req->pfn = 0;
	req->bytes_done = 0;
}

static int ukpb_validate_req(struct paper_ukpb_req *req, bool want_touch)
{
	const unsigned long user_va = (unsigned long)req->user_va;
	const unsigned long page_off = offset_in_page(user_va);
	unsigned long span = (unsigned long)req->span_bytes;

	req->status = PAPER_UKPB_STATUS_OK;
	ukpb_req_zero_outputs(req);

	if (req->abi_version != PAPER_UKPB_ABI_VERSION) {
		req->status = PAPER_UKPB_STATUS_BAD_RANGE;
		return 0;
	}

	if (user_va == 0) {
		req->status = PAPER_UKPB_STATUS_BAD_RANGE;
		return 0;
	}

	if (span == 0)
		span = PAGE_SIZE - page_off;
	if (span > PAGE_SIZE || page_off > PAGE_SIZE || span > PAGE_SIZE - page_off) {
		req->status = PAPER_UKPB_STATUS_BAD_RANGE;
		return 0;
	}
	if (!access_ok((void __user *)user_va, span)) {
		req->status = PAPER_UKPB_STATUS_NOT_PRESENT;
		return 0;
	}

	req->span_bytes = span;

	if (!want_touch)
		return 1;

	if (!(req->flags & (PAPER_UKPB_F_TOUCH_READ | PAPER_UKPB_F_TOUCH_WRITE))) {
		req->status = PAPER_UKPB_STATUS_BAD_RANGE;
		return 0;
	}

	if ((req->flags & PAPER_UKPB_F_TOUCH_READ) &&
	    (req->flags & PAPER_UKPB_F_TOUCH_WRITE)) {
		req->status = PAPER_UKPB_STATUS_BAD_RANGE;
		return 0;
	}

	if (req->touch_offset >= req->span_bytes) {
		req->status = PAPER_UKPB_STATUS_BAD_RANGE;
		return 0;
	}

	if (!(req->flags & PAPER_UKPB_F_TOUCH_CACHELINE)) {
		if (req->touch_len == 0)
			req->touch_len = 1;
		if (req->touch_len > req->span_bytes - req->touch_offset) {
			req->status = PAPER_UKPB_STATUS_BAD_RANGE;
			return 0;
		}
	}

	return 1;
}

static int ukpb_pin_user_page(struct paper_ukpb_req *req,
			      bool write,
			      struct ukpb_page_ctx *ctx)
{
	unsigned long user_va = (unsigned long)req->user_va;
	unsigned long page_base = user_va & PAGE_MASK;
	long pinned;
	unsigned int gup_flags = 0;

	memset(ctx, 0, sizeof(*ctx));
	ctx->page_off = offset_in_page(user_va);
	ctx->span_bytes = (unsigned long)req->span_bytes;

	if (write)
		gup_flags |= FOLL_WRITE;

	pinned = pin_user_pages_fast(page_base, 1, gup_flags, &ctx->page);
	if (pinned != 1) {
		req->status = PAPER_UKPB_STATUS_PIN_FAILED;
		if (pinned < 0)
			return (int)pinned;
		return 0;
	}

	ctx->direct_map_base = page_address(ctx->page);
	if (ctx->direct_map_base) {
		ctx->access_base = ctx->direct_map_base;
		return 1;
	}

	ctx->temp_map_base = kmap_local_page(ctx->page);
	ctx->access_base = ctx->temp_map_base;
	return 1;
}

static void ukpb_unpin_user_page(struct ukpb_page_ctx *ctx)
{
	if (!ctx)
		return;

	if (ctx->temp_map_base)
		kunmap_local(ctx->temp_map_base);
	if (ctx->page)
		unpin_user_page(ctx->page);

	memset(ctx, 0, sizeof(*ctx));
}

static void ukpb_fill_page_identity(struct paper_ukpb_req *req,
			    const struct ukpb_page_ctx *ctx)
{
	const unsigned long pfn = page_to_pfn(ctx->page);
	const unsigned long phys_page = (unsigned long)PFN_PHYS(pfn);

	req->pfn = pfn;
	req->phys_addr = phys_page + ctx->page_off;

	if (ctx->direct_map_base)
		req->kernel_alias_va = (__u64)((unsigned long)ctx->direct_map_base + ctx->page_off);
	else
		req->kernel_alias_va = 0;
}

static size_t ukpb_compute_touch(struct paper_ukpb_req *req,
			 const struct ukpb_page_ctx *ctx,
			 unsigned long *page_rel_off_out)
{
	unsigned long page_rel = ctx->page_off + (unsigned long)req->touch_offset;
	size_t len;

	if (req->flags & PAPER_UKPB_F_TOUCH_CACHELINE) {
		const unsigned long line_base =
			page_rel & ~(unsigned long)(PAPER_UKPB_CACHELINE_BYTES - 1u);
		page_rel = line_base;
		len = PAGE_SIZE - line_base;
		if (len > PAPER_UKPB_CACHELINE_BYTES)
			len = PAPER_UKPB_CACHELINE_BYTES;
	} else {
		len = (size_t)req->touch_len;
	}

	*page_rel_off_out = page_rel;
	return len;
}

static void ukpb_touch_read(struct paper_ukpb_req *req, const u8 *ptr, size_t len)
{
	u8 acc = 0;
	size_t i;

	for (i = 0; i < len; i++)
		acc ^= READ_ONCE(ptr[i]);

	req->write_value = acc;
	req->bytes_done = len;
}

static void ukpb_touch_write(struct paper_ukpb_req *req, u8 *ptr, size_t len)
{
	memset(ptr, (u8)req->write_value, len);
	smp_wmb();
	req->bytes_done = len;
}

static long ukpb_handle_query(struct paper_ukpb_req *req)
{
	struct ukpb_page_ctx ctx;
	const int pinned = ukpb_pin_user_page(req, false, &ctx);

	if (pinned <= 0)
		return 0;

	ukpb_fill_page_identity(req, &ctx);
	if ((req->flags & PAPER_UKPB_F_RETURN_KERNEL_ALIAS) && !req->kernel_alias_va)
		req->status = PAPER_UKPB_STATUS_NO_KERNEL_ALIAS;

	ukpb_unpin_user_page(&ctx);
	return 0;
}

static long ukpb_handle_touch(struct paper_ukpb_req *req)
{
	struct ukpb_page_ctx ctx;
	unsigned long page_rel_off;
	size_t len;
	u8 *ptr;
	const bool write = !!(req->flags & PAPER_UKPB_F_TOUCH_WRITE);
	const int pinned = ukpb_pin_user_page(req, write, &ctx);

	if (pinned <= 0)
		return 0;

	ukpb_fill_page_identity(req, &ctx);

	len = ukpb_compute_touch(req, &ctx, &page_rel_off);
	if (page_rel_off >= PAGE_SIZE || len == 0 || len > PAGE_SIZE - page_rel_off) {
		req->status = PAPER_UKPB_STATUS_BAD_RANGE;
		ukpb_unpin_user_page(&ctx);
		return 0;
	}

	ptr = (u8 *)ctx.access_base + page_rel_off;
	if (write)
		ukpb_touch_write(req, ptr, len);
	else
		ukpb_touch_read(req, ptr, len);

	if ((req->flags & PAPER_UKPB_F_RETURN_KERNEL_ALIAS) && !req->kernel_alias_va)
		req->status = PAPER_UKPB_STATUS_NO_KERNEL_ALIAS;
	else
		req->status = PAPER_UKPB_STATUS_OK;

	ukpb_unpin_user_page(&ctx);
	return 0;
}

static long ukpb_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	struct paper_ukpb_req req;
	int valid;

	if (!arg)
		return -EINVAL;

	if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
		return -EFAULT;

	switch (cmd) {
	case PAPER_UKPB_IOC_QUERY_USER_PAGE:
		valid = ukpb_validate_req(&req, false);
		if (valid > 0)
			ukpb_handle_query(&req);
		break;
	case PAPER_UKPB_IOC_TOUCH_USER_PAGE:
		valid = ukpb_validate_req(&req, true);
		if (valid > 0)
			ukpb_handle_touch(&req);
		break;
	default:
		return -ENOTTY;
	}

	if (copy_to_user((void __user *)arg, &req, sizeof(req)))
		return -EFAULT;
	return 0;
}

static int ukpb_open(struct inode *inode, struct file *filp)
{
	return 0;
}

static int ukpb_release(struct inode *inode, struct file *filp)
{
	return 0;
}

static const struct file_operations ukpb_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = ukpb_ioctl,
	.open = ukpb_open,
	.release = ukpb_release,
};

static struct miscdevice ukpb_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "paper_user_kernel_page_bridge",
	.fops = &ukpb_fops,
	.mode = 0666,
};

static int __init ukpb_init(void)
{
	const int ret = misc_register(&ukpb_dev);

	if (ret)
		pr_err("paper_user_kernel_page_bridge: register failed: %d\n", ret);
	else
		pr_info("paper_user_kernel_page_bridge: ready at /dev/%s\n", ukpb_dev.name);
	return ret;
}

static void __exit ukpb_exit(void)
{
	misc_deregister(&ukpb_dev);
	pr_info("paper_user_kernel_page_bridge: unloaded\n");
}

module_init(ukpb_init);
module_exit(ukpb_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("RISC-V uarch security research");
MODULE_DESCRIPTION("Bridge user pages to kernel direct-map aliases for PP experiments");
