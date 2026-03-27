// SPDX-License-Identifier: GPL-2.0
#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/uaccess.h>

#include "../../../paper_btb_kernel_probe.h"

extern char paper_bkbp_victim_src[];
extern char paper_bkbp_common_target[];
extern u64 paper_bkbp_train_repeat(u64 x, u64 reps);
extern u64 paper_bkbp_probe_once_timed(u64 x);

static long paper_bkbp_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
    switch (cmd) {
    case PAPER_BKBP_IOC_QUERY_INFO: {
        struct paper_bkbp_info info;

        if (copy_from_user(&info, (void __user *)arg, sizeof(info)))
            return -EFAULT;
        if (info.abi_version != PAPER_BKBP_ABI_VERSION) {
            info.status = PAPER_BKBP_STATUS_BAD_REQ;
        } else {
            info.victim_pc = (u64)(uintptr_t)paper_bkbp_victim_src;
            info.target_pc = (u64)(uintptr_t)paper_bkbp_common_target;
            info.branch_offset_in_line = info.victim_pc & 0x3fu;
            info.status = PAPER_BKBP_STATUS_OK;
        }
        if (copy_to_user((void __user *)arg, &info, sizeof(info)))
            return -EFAULT;
        return 0;
    }
    case PAPER_BKBP_IOC_TRAIN_SELF: {
        struct paper_bkbp_req req;

        if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
            return -EFAULT;
        if (req.abi_version != PAPER_BKBP_ABI_VERSION || req.reps == 0) {
            req.status = PAPER_BKBP_STATUS_BAD_REQ;
        } else {
            req.sink = paper_bkbp_train_repeat(1, req.reps);
            req.status = PAPER_BKBP_STATUS_OK;
        }
        if (copy_to_user((void __user *)arg, &req, sizeof(req)))
            return -EFAULT;
        return 0;
    }
    case PAPER_BKBP_IOC_PROBE_ONCE: {
        struct paper_bkbp_req req;

        if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
            return -EFAULT;
        if (req.abi_version != PAPER_BKBP_ABI_VERSION) {
            req.status = PAPER_BKBP_STATUS_BAD_REQ;
        } else {
            req.cycles = paper_bkbp_probe_once_timed(1);
            req.status = PAPER_BKBP_STATUS_OK;
        }
        if (copy_to_user((void __user *)arg, &req, sizeof(req)))
            return -EFAULT;
        return 0;
    }
    default:
        return -EINVAL;
    }
}

static const struct file_operations paper_bkbp_fops = {
    .owner = THIS_MODULE,
    .unlocked_ioctl = paper_bkbp_ioctl,
#ifdef CONFIG_COMPAT
    .compat_ioctl = paper_bkbp_ioctl,
#endif
};

static struct miscdevice paper_bkbp_dev = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = "paper_btb_kernel_probe",
    .fops = &paper_bkbp_fops,
    .mode = 0666,
};

static int __init paper_bkbp_init(void)
{
    int ret = misc_register(&paper_bkbp_dev);

    if (ret)
        pr_err("paper_btb_kernel_probe: register failed: %d\n", ret);
    else
        pr_info("paper_btb_kernel_probe: ready at /dev/%s victim_pc=%px\n",
                paper_bkbp_dev.name, paper_bkbp_victim_src);
    return ret;
}

static void __exit paper_bkbp_exit(void)
{
    misc_deregister(&paper_bkbp_dev);
    pr_info("paper_btb_kernel_probe: unloaded\n");
}

module_init(paper_bkbp_init);
module_exit(paper_bkbp_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("OpenAI");
MODULE_DESCRIPTION("Research-only dedicated kernel BTB probe");
