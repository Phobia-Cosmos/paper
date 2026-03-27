#ifndef PAPER_BTB_KERNEL_PROBE_H
#define PAPER_BTB_KERNEL_PROBE_H

#include <linux/ioctl.h>
#include <linux/types.h>

#define PAPER_BKBP_ABI_VERSION 1u
#define PAPER_BKBP_DEFAULT_DEVICE "/dev/paper_btb_kernel_probe"

enum paper_bkbp_status {
    PAPER_BKBP_STATUS_OK = 0,
    PAPER_BKBP_STATUS_BAD_REQ = 1,
};

struct paper_bkbp_info {
    __u32 abi_version;
    __u32 reserved0;
    __u64 victim_pc;
    __u64 target_pc;
    __u64 branch_offset_in_line;
    __s32 status;
    __s32 reserved1;
};

struct paper_bkbp_req {
    __u32 abi_version;
    __u32 reserved0;
    __u64 reps;
    __u64 cycles;
    __u64 sink;
    __s32 status;
    __s32 reserved1;
};

#define PAPER_BKBP_IOC_MAGIC 'K'
#define PAPER_BKBP_IOC_QUERY_INFO _IOWR(PAPER_BKBP_IOC_MAGIC, 0x60, struct paper_bkbp_info)
#define PAPER_BKBP_IOC_TRAIN_SELF _IOWR(PAPER_BKBP_IOC_MAGIC, 0x61, struct paper_bkbp_req)
#define PAPER_BKBP_IOC_PROBE_ONCE _IOWR(PAPER_BKBP_IOC_MAGIC, 0x62, struct paper_bkbp_req)

static inline void paper_bkbp_info_init(struct paper_bkbp_info *info)
{
    if (!info)
        return;
    info->abi_version = PAPER_BKBP_ABI_VERSION;
    info->reserved0 = 0;
    info->victim_pc = 0;
    info->target_pc = 0;
    info->branch_offset_in_line = 0;
    info->status = PAPER_BKBP_STATUS_OK;
    info->reserved1 = 0;
}

static inline void paper_bkbp_req_init(struct paper_bkbp_req *req, __u64 reps)
{
    if (!req)
        return;
    req->abi_version = PAPER_BKBP_ABI_VERSION;
    req->reserved0 = 0;
    req->reps = reps;
    req->cycles = 0;
    req->sink = 0;
    req->status = PAPER_BKBP_STATUS_OK;
    req->reserved1 = 0;
}

#endif
