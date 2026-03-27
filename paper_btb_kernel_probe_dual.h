#ifndef PAPER_BTB_KERNEL_PROBE_DUAL_H
#define PAPER_BTB_KERNEL_PROBE_DUAL_H

#include <linux/ioctl.h>
#include <linux/types.h>

#define PAPER_BTKD_ABI_VERSION 1u
#define PAPER_BTKD_DEFAULT_DEVICE "/dev/paper_btb_kernel_probe_dual"

enum paper_btkd_status {
    PAPER_BTKD_STATUS_OK = 0,
    PAPER_BTKD_STATUS_BAD_REQ = 1,
    PAPER_BTKD_STATUS_BAD_VICTIM = 2,
};

enum paper_btkd_victim_id {
    PAPER_BTKD_VICTIM_A = 0,
    PAPER_BTKD_VICTIM_B = 1,
};

struct paper_btkd_info {
    __u32 abi_version;
    __u32 reserved0;
    __u64 victim_a_pc;
    __u64 victim_b_pc;
    __u64 target_pc;
    __u64 branch_offset_a;
    __u64 branch_offset_b;
    __s32 status;
    __s32 reserved1;
};

struct paper_btkd_req {
    __u32 abi_version;
    __u32 victim_id;
    __u64 reps;
    __u64 cycles;
    __u64 sink;
    __s32 status;
    __s32 reserved1;
};

#define PAPER_BTKD_IOC_MAGIC 'D'
#define PAPER_BTKD_IOC_QUERY_INFO _IOWR(PAPER_BTKD_IOC_MAGIC, 0x70, struct paper_btkd_info)
#define PAPER_BTKD_IOC_TRAIN_SELF _IOWR(PAPER_BTKD_IOC_MAGIC, 0x71, struct paper_btkd_req)
#define PAPER_BTKD_IOC_PROBE_ONCE _IOWR(PAPER_BTKD_IOC_MAGIC, 0x72, struct paper_btkd_req)

static inline void paper_btkd_info_init(struct paper_btkd_info *info)
{
    if (!info)
        return;
    info->abi_version = PAPER_BTKD_ABI_VERSION;
    info->reserved0 = 0;
    info->victim_a_pc = 0;
    info->victim_b_pc = 0;
    info->target_pc = 0;
    info->branch_offset_a = 0;
    info->branch_offset_b = 0;
    info->status = PAPER_BTKD_STATUS_OK;
    info->reserved1 = 0;
}

static inline void paper_btkd_req_init(struct paper_btkd_req *req, __u32 victim_id, __u64 reps)
{
    if (!req)
        return;
    req->abi_version = PAPER_BTKD_ABI_VERSION;
    req->victim_id = victim_id;
    req->reps = reps;
    req->cycles = 0;
    req->sink = 0;
    req->status = PAPER_BTKD_STATUS_OK;
    req->reserved1 = 0;
}

#endif
