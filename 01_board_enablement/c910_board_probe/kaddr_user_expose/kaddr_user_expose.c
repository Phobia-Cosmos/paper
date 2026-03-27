// SPDX-License-Identifier: GPL-2.0-only
/*
 * kaddr_user_expose.c
 *
 * Purpose:
 *   Build a dedicated kernel executable page K that contains only:
 *     1023 x nop
 *     1 x ret
 *   and provide a procfs control surface that toggles the RISC-V _PAGE_USER
 *   permission bit on the leaf PTE covering K.
 *
 * Why this exists:
 *   It is a local experiment scaffold for the paper discussion:
 *     "allocate a kernel address K ... and by changing the PTE attributes of
 *      K, make it accessible to user space".
 *
 * Important caveats:
 *   - Untested in this repository as of 2026-03-18.
 *   - This changes a shared kernel mapping; exposing K may make it reachable
 *     from every user process on the machine, not just one process.
 *   - This is for isolated lab boards only.
 *
 * Notes:
 *   - We deliberately place the stub in its own page-aligned executable
 *     section so that changing the PTE does not expose unrelated module code.
 *   - We do NOT modify instruction bytes after module load, so a TLB flush is
 *     the key architectural synchronization step here.
 */

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mm.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/uaccess.h>

#include <asm/pgtable.h>
#include <asm/tlbflush.h>

#define PROC_NAME "kaddr_user_expose"

/*
 * Emit one dedicated 4 KiB executable page:
 *   - page aligned
 *   - 1023 32-bit NOPs
 *   - one 32-bit RET
 *
 * .option norvc forces 32-bit encodings even when the compressed extension is
 * available, so the section size stays exactly one 4 KiB page.
 */
asm(
".pushsection .kue_stub, \"ax\", @progbits\n"
".option push\n"
".option norvc\n"
".balign 4096\n"
".global kue_stub_page\n"
"kue_stub_page:\n"
".rept 1023\n"
"nop\n"
".endr\n"
"ret\n"
".global kue_stub_page_end\n"
"kue_stub_page_end:\n"
".option pop\n"
".popsection\n");

extern char kue_stub_page[];
extern char kue_stub_page_end[];

static struct proc_dir_entry *g_proc;
static unsigned long g_stub_addr;
static unsigned long g_stub_page;
static bool g_saved_original;
static bool g_exposed_to_user;
static pte_t g_original_pte;

static pte_t *kue_lookup_kernel_pte(unsigned long addr)
{
	pgd_t *pgd;
	p4d_t *p4d;
	pud_t *pud;
	pmd_t *pmd;
	pte_t *ptep;

	pgd = pgd_offset_k(addr);
	if (pgd_none(*pgd) || pgd_bad(*pgd))
		return NULL;

	p4d = p4d_offset(pgd, addr);
	if (p4d_none(*p4d) || p4d_bad(*p4d))
		return NULL;

#ifdef p4d_leaf
	if (p4d_leaf(*p4d))
		return NULL;
#endif

	pud = pud_offset(p4d, addr);
	if (pud_none(*pud) || pud_bad(*pud))
		return NULL;

	if (pud_leaf(*pud))
		return NULL;

	pmd = pmd_offset(pud, addr);
	if (pmd_none(*pmd) || pmd_bad(*pmd))
		return NULL;

	if (pmd_leaf(*pmd))
		return NULL;

	ptep = pte_offset_kernel(pmd, addr);
	if (!ptep)
		return NULL;

	return ptep;
}

static int kue_apply_user_bit(bool enable)
{
	pte_t *ptep;
	pte_t cur_pte;
	pte_t new_pte;
	unsigned long new_val;

	ptep = kue_lookup_kernel_pte(g_stub_addr);
	if (!ptep)
		return -ENOENT;

	cur_pte = READ_ONCE(*ptep);
	if (!pte_present(cur_pte))
		return -ENOENT;

	if (!g_saved_original) {
		g_original_pte = cur_pte;
		g_saved_original = true;
	}

	if (enable) {
		new_val = pte_val(g_original_pte);
		new_val |= _PAGE_USER;
		new_val |= _PAGE_READ;
		new_val |= _PAGE_EXEC;
		new_pte = __pte(new_val);
	} else {
		new_pte = g_original_pte;
	}

	set_pte_at(&init_mm, g_stub_addr, ptep, new_pte);
	flush_tlb_kernel_range(g_stub_page, g_stub_page + PAGE_SIZE);
	g_exposed_to_user = enable;

	pr_info("kaddr_user_expose: K=0x%lx page=0x%lx exposed=%d old_pte=0x%lx new_pte=0x%lx\n",
		g_stub_addr, g_stub_page, enable,
		(unsigned long)pte_val(cur_pte),
		(unsigned long)pte_val(new_pte));

	return 0;
}

static int kue_status_show(struct seq_file *m, void *v)
{
	pte_t *ptep;
	unsigned long cur_pte = 0;

	(void)v;

	ptep = kue_lookup_kernel_pte(g_stub_addr);
	if (ptep)
		cur_pte = (unsigned long)pte_val(READ_ONCE(*ptep));

	seq_printf(m, "stub_addr=0x%016lx\n", g_stub_addr);
	seq_printf(m, "stub_page=0x%016lx\n", g_stub_page);
	seq_printf(m, "stub_size=%lu\n", (unsigned long)(kue_stub_page_end - kue_stub_page));
	seq_printf(m, "exposed_to_user=%d\n", g_exposed_to_user ? 1 : 0);
	seq_printf(m, "saved_original=%d\n", g_saved_original ? 1 : 0);
	seq_printf(m, "current_pte=0x%016lx\n", cur_pte);
	if (g_saved_original)
		seq_printf(m, "original_pte=0x%016lx\n",
			   (unsigned long)pte_val(g_original_pte));
	seq_puts(m, "write: 1/on/true to expose, 0/off/false to restore\n");
	seq_puts(m, "note: this only targets direct user CPU access to K; syscall uaccess still checks TASK_SIZE\n");

	return 0;
}

static int kue_status_open(struct inode *inode, struct file *file)
{
	return single_open(file, kue_status_show, NULL);
}

static ssize_t kue_status_write(struct file *file, const char __user *buf,
				size_t count, loff_t *ppos)
{
	char kbuf[32];
	bool enable;
	int ret;

	(void)file;
	(void)ppos;

	if (count == 0)
		return 0;
	if (count >= sizeof(kbuf))
		return -EINVAL;
	if (copy_from_user(kbuf, buf, count))
		return -EFAULT;
	kbuf[count] = '\0';
	strim(kbuf);

	ret = kstrtobool(kbuf, &enable);
	if (ret)
		return ret;

	ret = kue_apply_user_bit(enable);
	if (ret)
		return ret;

	return count;
}

static const struct proc_ops kue_proc_ops = {
	.proc_open    = kue_status_open,
	.proc_read    = seq_read,
	.proc_lseek   = seq_lseek,
	.proc_release = single_release,
	.proc_write   = kue_status_write,
};

static int __init kue_init(void)
{
	size_t stub_size = (size_t)(kue_stub_page_end - kue_stub_page);

	g_stub_addr = (unsigned long)kue_stub_page;
	g_stub_page = g_stub_addr & PAGE_MASK;

	if (stub_size != PAGE_SIZE) {
		pr_err("kaddr_user_expose: stub section size=%zu, expected %lu\n",
		       stub_size, PAGE_SIZE);
		return -EINVAL;
	}
	if (g_stub_addr != g_stub_page) {
		pr_err("kaddr_user_expose: stub not page aligned: 0x%lx\n",
		       g_stub_addr);
		return -EINVAL;
	}

	g_proc = proc_create(PROC_NAME, 0600, NULL, &kue_proc_ops);
	if (!g_proc)
		return -ENOMEM;

	pr_info("kaddr_user_expose: loaded\n");
	pr_info("kaddr_user_expose: stub_addr=0x%lx stub_page=0x%lx size=%zu\n",
		g_stub_addr, g_stub_page, stub_size);
	pr_info("kaddr_user_expose: read /proc/%s and write 1 or 0 to toggle _PAGE_USER\n",
		PROC_NAME);

	return 0;
}

static void __exit kue_exit(void)
{
	if (g_exposed_to_user)
		kue_apply_user_bit(false);

	if (g_proc)
		proc_remove(g_proc);

	pr_info("kaddr_user_expose: unloaded\n");
}

module_init(kue_init);
module_exit(kue_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("OpenAI Codex");
MODULE_DESCRIPTION("Expose one dedicated kernel executable page K to user mode by toggling _PAGE_USER");
