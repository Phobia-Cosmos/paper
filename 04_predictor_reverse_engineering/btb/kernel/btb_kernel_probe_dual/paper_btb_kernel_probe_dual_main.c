// SPDX-License-Identifier: GPL-2.0
#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/uaccess.h>

#include "../../../paper_btb_kernel_probe_dual.h"

extern char paper_btkd_victim_a_src[];
extern char paper_btkd_victim_b_src[];
extern char paper_btkd_common_target[];
extern u64 paper_btkd_train_a_repeat(u64 x, u64 reps);
extern u64 paper_btkd_train_b_repeat(u64 x, u64 reps);
extern u64 paper_btkd_probe_a_once_timed(u64 x);
extern u64 paper_btkd_probe_b_once_timed(u64 x);

static long paper_btkd_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
    switch (cmd) {
    case PAPER_BTKD_IOC_QUERY_INFO: {
        struct paper_btkd_info info;

        if (copy_from_user(&info, (void __user *)arg, sizeof(info)))
            return -EFAULT;
        if (info.abi_version != PAPER_BTKD_ABI_VERSION) {
            info.status = PAPER_BTKD_STATUS_BAD_REQ;
        } else {
            info.victim_a_pc = (u64)(uintptr_t)paper_btkd_victim_a_src;
            info.victim_b_pc = (u64)(uintptr_t)paper_btkd_victim_b_src;
            info.target_pc = (u64)(uintptr_t)paper_btkd_common_target;
            info.branch_offset_a = info.victim_a_pc & 0x3fu;
            info.branch_offset_b = info.victim_b_pc & 0x3fu;
            info.status = PAPER_BTKD_STATUS_OK;
        }
        if (copy_to_user((void __user *)arg, &info, sizeof(info)))
            return -EFAULT;
        return 0;
    }
    case PAPER_BTKD_IOC_TRAIN_SELF: {
        struct paper_btkd_req req;

        if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
            return -EFAULT;
        if (req.abi_version != PAPER_BTKD_ABI_VERSION || req.reps == 0) {
            req.status = PAPER_BTKD_STATUS_BAD_REQ;
        } else if (req.victim_id == PAPER_BTKD_VICTIM_A) {
            req.sink = paper_btkd_train_a_repeat(1, req.reps);
            req.status = PAPER_BTKD_STATUS_OK;
        } else if (req.victim_id == PAPER_BTKD_VICTIM_B) {
            req.sink = paper_btkd_train_b_repeat(1, req.reps);
            req.status = PAPER_BTKD_STATUS_OK;
        } else {
            req.status = PAPER_BTKD_STATUS_BAD_VICTIM;
        }
        if (copy_to_user((void __user *)arg, &req, sizeof(req)))
            return -EFAULT;
        return 0;
    }
    case PAPER_BTKD_IOC_PROBE_ONCE: {
        struct paper_btkd_req req;

        if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
            return -EFAULT;
        if (req.abi_version != PAPER_BTKD_ABI_VERSION) {
            req.status = PAPER_BTKD_STATUS_BAD_REQ;
        } else if (req.victim_id == PAPER_BTKD_VICTIM_A) {
            req.cycles = paper_btkd_probe_a_once_timed(1);
            req.status = PAPER_BTKD_STATUS_OK;
        } else if (req.victim_id == PAPER_BTKD_VICTIM_B) {
            req.cycles = paper_btkd_probe_b_once_timed(1);
            req.status = PAPER_BTKD_STATUS_OK;
        } else {
            req.status = PAPER_BTKD_STATUS_BAD_VICTIM;
        }
        if (copy_to_user((void __user *)arg, &req, sizeof(req)))
            return -EFAULT;
        return 0;
    }
    default:
        return -EINVAL;
    }
}

static const struct file_operations paper_btkd_fops = {
    .owner = THIS_MODULE,
    .unlocked_ioctl = paper_btkd_ioctl,
#ifdef CONFIG_COMPAT
    .compat_ioctl = paper_btkd_ioctl,
#endif
};

static struct miscdevice paper_btkd_dev = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = "paper_btb_kernel_probe_dual",
    .fops = &paper_btkd_fops,
    .mode = 0666,
};

static int __init paper_btkd_init(void)
{
    int ret = misc_register(&paper_btkd_dev);

    if (ret) {
        pr_err("paper_btb_kernel_probe_dual: register failed: %d\n", ret);
    } else {
        pr_info("paper_btb_kernel_probe_dual: ready at /dev/%s victim_a=%px victim_b=%px\n",
                paper_btkd_dev.name,
                paper_btkd_victim_a_src,
                paper_btkd_victim_b_src);
    }
    return ret;
}

static void __exit paper_btkd_exit(void)
{
    misc_deregister(&paper_btkd_dev);
    pr_info("paper_btb_kernel_probe_dual: unloaded\n");
}

module_init(paper_btkd_init);
module_exit(paper_btkd_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("OpenAI");
MODULE_DESCRIPTION("Research-only dual-victim kernel BTB probe");
