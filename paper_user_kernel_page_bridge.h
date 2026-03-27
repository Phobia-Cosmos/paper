#ifndef PAPER_USER_KERNEL_PAGE_BRIDGE_H
#define PAPER_USER_KERNEL_PAGE_BRIDGE_H

#include <linux/ioctl.h>
#include <linux/types.h>

#ifdef __KERNEL__
#include <linux/string.h>
#else
#include <string.h>
#endif

#define PAPER_UKPB_ABI_VERSION 1u
#define PAPER_UKPB_DEFAULT_DEVICE "/dev/paper_user_kernel_page_bridge"

/* 这个 ABI 只解决一件事：
 * 让用户态把“某个 user VA 所在页”显式交给内核，要求内核：
 * 1) pin / fault in 该页；
 * 2) 在内核侧取得它的可访问别名（direct-map alias 或 kmap_local_page）；
 * 3) 可选地返回 PFN / PA / kernel alias VA；
 * 4) 可选地对该页做一次 read/write touch。
 *
 * 这样就能搭出：user prime -> kernel touch -> user probe 的最小桥。 */
enum paper_ukpb_flags {
    PAPER_UKPB_F_TOUCH_READ          = 1ull << 0,
    PAPER_UKPB_F_TOUCH_WRITE         = 1ull << 1,
    PAPER_UKPB_F_RETURN_PFN          = 1ull << 2,
    PAPER_UKPB_F_RETURN_PHYS         = 1ull << 3,
    PAPER_UKPB_F_RETURN_KERNEL_ALIAS = 1ull << 4,
    PAPER_UKPB_F_TOUCH_CACHELINE     = 1ull << 5,
};

enum paper_ukpb_status {
    PAPER_UKPB_STATUS_OK = 0,
    PAPER_UKPB_STATUS_NOT_PRESENT = 1,
    PAPER_UKPB_STATUS_PIN_FAILED = 2,
    PAPER_UKPB_STATUS_NO_KERNEL_ALIAS = 3,
    PAPER_UKPB_STATUS_BAD_RANGE = 4,
};

struct paper_ukpb_req {
    __u32 abi_version;
    __u32 reserved0;
    __u64 user_va;
    __u64 span_bytes;
    __u64 touch_offset;
    __u64 touch_len;
    __u64 write_value;
    __u64 flags;
    __u64 phys_addr;
    __u64 kernel_alias_va;
    __u64 pfn;
    __u64 bytes_done;
    __s32 status;
    __s32 reserved1;
};

#define PAPER_UKPB_IOC_MAGIC 'U'
#define PAPER_UKPB_IOC_QUERY_USER_PAGE _IOWR(PAPER_UKPB_IOC_MAGIC, 0x40, struct paper_ukpb_req)
#define PAPER_UKPB_IOC_TOUCH_USER_PAGE _IOWR(PAPER_UKPB_IOC_MAGIC, 0x41, struct paper_ukpb_req)

static inline void paper_ukpb_req_init(struct paper_ukpb_req *req,
                                       __u64 user_va,
                                       __u64 span_bytes)
{
    if (!req)
        return;

    memset(req, 0, sizeof(*req));
    req->abi_version = PAPER_UKPB_ABI_VERSION;
    req->user_va = user_va;
    req->span_bytes = span_bytes;
}

/* 建议的 kernel-side 实现骨架：
 * - QUERY_USER_PAGE:
 *     pin_user_pages_fast(user_va & PAGE_MASK, 1, FOLL_WRITE?, &page)
 *     pfn  = page_to_pfn(page)
 *     phys = PFN_PHYS(pfn) + offset_in_page(user_va)
 *     kaddr = page_address(page); 若为空则 kmap_local_page(page)
 *     按 flags 回填 PFN / phys / kernel alias
 *     unpin_user_page(page)
 * - TOUCH_USER_PAGE:
 *     同上拿到 page + kaddr
 *     对 kaddr + offset 做 read 或 write（可选 cacheline 粒度）
 *     返回 bytes_done / status
 *
 * 也就是说，用户态不需要自己知道 direct-map VA；它只需要把 user VA 交给内核即可。 */

#endif
