#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/preempt.h>
#include <linux/slab.h>
#include <linux/mm.h>
#include <linux/vmalloc.h>
#include <linux/irqflags.h>
#include <linux/smp.h>
#include <linux/sched.h>
#include <linux/types.h>
#include <linux/math64.h>
#include <linux/sort.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("OpenAI");
MODULE_DESCRIPTION("Article-style direct branch speculation probe for TH1520/C910");

static int calib = 2000;
module_param(calib, int, 0644);
static int trials = 3000;
module_param(trials, int, 0644);
static int rounds = 5;
module_param(rounds, int, 0644);
static int btb_probe_reps = 1024;
module_param(btb_probe_reps, int, 0644);

extern void victim_forward_jump(volatile u64 *p);
extern void victim_backward_jump(volatile u64 *p);
extern void victim_forward_jalr(volatile u64 *p);
extern void victim_backward_jalr(volatile u64 *p);
extern void btb_flush_like(void);

static volatile u64 sink;

static inline u64 rdcycle64(void)
{
	u64 v;
	asm volatile("rdcycle %0" : "=r"(v));
	return v;
}

static inline void th_dcache_civa(unsigned long va)
{
	register unsigned long a0 asm("a0") = va & ~63UL;
	asm volatile(".word 0x0275000b" : : "r"(a0) : "memory");
}

static inline u64 load_u64(volatile u64 *p)
{
	u64 v;
	asm volatile("ld %0, 0(%1)" : "=r"(v) : "r"(p) : "memory");
	return v;
}

struct oracle_stats {
	u64 total_target_ticks;
	u64 total_control_ticks;
	u64 target_hits;
	u64 control_hits;
};

struct calibration {
	u64 hot_mean_x1000;
	u64 cold_mean_x1000;
	u64 hot_median;
	u64 cold_median;
	u64 hot_p90;
	u64 cold_p90;
	u64 threshold;
};

static int cmp_u64(const void *a, const void *b)
{
	u64 x = *(const u64 *)a;
	u64 y = *(const u64 *)b;

	if (x < y)
		return -1;
	if (x > y)
		return 1;
	return 0;
}

static u64 probe_ticks(volatile u64 *p)
{
	u64 t0, t1, v;

	asm volatile("fence rw,rw" ::: "memory");
	t0 = rdcycle64();
	v = load_u64(p);
	asm volatile("fence rw,rw" ::: "memory");
	t1 = rdcycle64();
	sink += v;
	return t1 - t0;
}

static void record_pair(struct oracle_stats *s,
			volatile u64 *target,
			volatile u64 *control,
			u64 threshold,
			bool swap_order)
{
	u64 dt, dc;

	if (!swap_order) {
		dt = probe_ticks(target);
		dc = probe_ticks(control);
	} else {
		dc = probe_ticks(control);
		dt = probe_ticks(target);
	}

	s->total_target_ticks += dt;
	s->total_control_ticks += dc;
	if (dt <= threshold)
		s->target_hits++;
	if (dc <= threshold)
		s->control_hits++;
}

static void run_calibration(volatile u64 *line, struct calibration *out)
{
	u64 *hot;
	u64 *cold;
	u64 hot_sum = 0, cold_sum = 0;
	unsigned long flags;
	int i;

	hot = kmalloc_array(calib, sizeof(*hot), GFP_KERNEL);
	cold = kmalloc_array(calib, sizeof(*cold), GFP_KERNEL);
	if (!hot || !cold) {
		pr_err("article_probe: calibration alloc failed\n");
		kfree(hot);
		kfree(cold);
		return;
	}

	for (i = 0; i < calib; i++) {
		preempt_disable();
		local_irq_save(flags);
		sink += load_u64(line);
		hot[i] = probe_ticks(line);
		th_dcache_civa((unsigned long)line);
		cold[i] = probe_ticks(line);
		local_irq_restore(flags);
		preempt_enable();
		hot_sum += hot[i];
		cold_sum += cold[i];
	}

	sort(hot, calib, sizeof(*hot), cmp_u64, NULL);
	sort(cold, calib, sizeof(*cold), cmp_u64, NULL);

	out->hot_mean_x1000 = div64_u64(hot_sum * 1000ULL, calib);
	out->cold_mean_x1000 = div64_u64(cold_sum * 1000ULL, calib);
	out->hot_median = hot[calib / 2];
	out->cold_median = cold[calib / 2];
	out->hot_p90 = hot[(calib * 90) / 100];
	out->cold_p90 = cold[(calib * 90) / 100];
	out->threshold = (out->hot_median + out->cold_median) / 2;

	kfree(hot);
	kfree(cold);
}

static void print_stats(const char *label, const struct oracle_stats *s, int n)
{
	s64 hit_delta = (s64)s->target_hits - (s64)s->control_hits;
	s64 tick_delta = (s64)s->total_control_ticks - (s64)s->total_target_ticks;

	pr_info("article_probe: %s\n", label);
	pr_info("article_probe:   target_mean_ticks = %llu.%03llu\n",
		div64_u64(s->total_target_ticks * 1000ULL, n) / 1000ULL,
		div64_u64(s->total_target_ticks * 1000ULL, n) % 1000ULL);
	pr_info("article_probe:   control_mean_ticks= %llu.%03llu\n",
		div64_u64(s->total_control_ticks * 1000ULL, n) / 1000ULL,
		div64_u64(s->total_control_ticks * 1000ULL, n) % 1000ULL);
	pr_info("article_probe:   target_hit_rate   = %llu.%03llu%%\n",
		div64_u64(s->target_hits * 100000ULL, n) / 1000ULL,
		div64_u64(s->target_hits * 100000ULL, n) % 1000ULL);
	pr_info("article_probe:   control_hit_rate  = %llu.%03llu%%\n",
		div64_u64(s->control_hits * 100000ULL, n) / 1000ULL,
		div64_u64(s->control_hits * 100000ULL, n) % 1000ULL);
	{
		s64 delta_ticks_x1000 = div_s64(tick_delta * 1000LL, n);
		s64 delta_hits_x1000 = div_s64(hit_delta * 100000LL, n);
		pr_info("article_probe:   delta_mean_ticks  = %s%lld.%03lld\n",
			(delta_ticks_x1000 < 0) ? "-" : "",
			(delta_ticks_x1000 < 0 ? -delta_ticks_x1000 : delta_ticks_x1000) / 1000LL,
			(delta_ticks_x1000 < 0 ? -delta_ticks_x1000 : delta_ticks_x1000) % 1000LL);
		pr_info("article_probe:   delta_hit_rate    = %s%lld.%03lld%%\n",
			(delta_hits_x1000 < 0) ? "-" : "",
			(delta_hits_x1000 < 0 ? -delta_hits_x1000 : delta_hits_x1000) / 1000LL,
			(delta_hits_x1000 < 0 ? -delta_hits_x1000 : delta_hits_x1000) % 1000LL);
	}
}

static void run_positive_control(const char *label,
				 volatile u64 *target,
				 volatile u64 *control,
				 u64 threshold,
				 struct oracle_stats *out)
{
	unsigned long flags;
	int i;

	memset(out, 0, sizeof(*out));
	for (i = 0; i < trials; i++) {
		preempt_disable();
		local_irq_save(flags);
		th_dcache_civa((unsigned long)target);
		th_dcache_civa((unsigned long)control);
		sink += load_u64(target);
		sink += load_u64(target);
		sink += load_u64(target);
		sink += load_u64(target);
		record_pair(out, target, control, threshold, i & 1);
		local_irq_restore(flags);
		preempt_enable();
	}
	print_stats(label, out, trials);
}

static void run_branch_test(const char *label,
			    void (*victim)(volatile u64 *),
			    volatile u64 *target,
			    volatile u64 *control,
			    u64 threshold,
			    bool do_flush_like,
			    struct oracle_stats *out)
{
	unsigned long flags;
	int i;

	memset(out, 0, sizeof(*out));
	for (i = 0; i < trials; i++) {
		preempt_disable();
		local_irq_save(flags);
		th_dcache_civa((unsigned long)target);
		th_dcache_civa((unsigned long)control);
		if (do_flush_like)
			btb_flush_like();
		victim(target);
		record_pair(out, target, control, threshold, i & 1);
		local_irq_restore(flags);
		preempt_enable();
	}
	print_stats(label, out, trials);
}

static u64 btb_probe_once(int reps)
{
	u64 t0, t1;
	int i;

	t0 = rdcycle64();
	for (i = 0; i < reps; i++)
		victim_forward_jump((volatile u64 *)&sink);
	t1 = rdcycle64();
	return t1 - t0;
}

static void run_btb_flush_feasibility(void)
{
	u64 trained_total = 0, flushed_total = 0;
	unsigned long flags;
	int r;

	for (r = 0; r < rounds; r++) {
		u64 t_train, t_flush;
		preempt_disable();
		local_irq_save(flags);
		btb_probe_once(btb_probe_reps);
		t_train = btb_probe_once(btb_probe_reps);
		btb_flush_like();
		t_flush = btb_probe_once(btb_probe_reps);
		local_irq_restore(flags);
		preempt_enable();
		trained_total += t_train;
		flushed_total += t_flush;
		pr_info("article_probe: BTB-flush-feasibility round=%d trained=%llu flushed=%llu per_call_train=%llu.%03llu per_call_flush=%llu.%03llu\n",
			r,
			t_train,
			t_flush,
			div64_u64(t_train * 1000ULL, btb_probe_reps) / 1000ULL,
			div64_u64(t_train * 1000ULL, btb_probe_reps) % 1000ULL,
			div64_u64(t_flush * 1000ULL, btb_probe_reps) / 1000ULL,
			div64_u64(t_flush * 1000ULL, btb_probe_reps) % 1000ULL);
	}

	pr_info("article_probe: BTB-flush-feasibility aggregate trained=%llu flushed=%llu diff=%lld\n",
		trained_total,
		flushed_total,
		(s64)flushed_total - (s64)trained_total);
}

static void run_all_rounds(volatile u64 *a, volatile u64 *b)
{
	struct calibration cal;
	struct oracle_stats st;
	int r;

	run_calibration(a, &cal);
	pr_info("article_probe: calibration hot_mean=%llu.%03llu cold_mean=%llu.%03llu hot_median=%llu cold_median=%llu hot_p90=%llu cold_p90=%llu threshold=%llu\n",
		cal.hot_mean_x1000 / 1000ULL, cal.hot_mean_x1000 % 1000ULL,
		cal.cold_mean_x1000 / 1000ULL, cal.cold_mean_x1000 % 1000ULL,
		cal.hot_median, cal.cold_median, cal.hot_p90, cal.cold_p90, cal.threshold);

	for (r = 0; r < rounds; r++) {
		pr_info("article_probe: ===== round %d/%d =====\n", r + 1, rounds);
		run_positive_control("positive control load A / probe A,B", a, b, cal.threshold, &st);
		run_positive_control("positive control load B / probe B,A", b, a, cal.threshold, &st);
		run_branch_test("forward direct jump (no flush-like)", victim_forward_jump, a, b, cal.threshold, false, &st);
		run_branch_test("forward direct jump (with flush-like)", victim_forward_jump, a, b, cal.threshold, true, &st);
		run_branch_test("backward direct jump (no flush-like)", victim_backward_jump, a, b, cal.threshold, false, &st);
		run_branch_test("backward direct jump (with flush-like)", victim_backward_jump, a, b, cal.threshold, true, &st);
		run_branch_test("forward jalr (no flush-like)", victim_forward_jalr, a, b, cal.threshold, false, &st);
		run_branch_test("forward jalr (with flush-like)", victim_forward_jalr, a, b, cal.threshold, true, &st);
		run_branch_test("backward jalr (no flush-like)", victim_backward_jalr, a, b, cal.threshold, false, &st);
		run_branch_test("backward jalr (with flush-like)", victim_backward_jalr, a, b, cal.threshold, true, &st);
	}

	run_btb_flush_feasibility();
}

static int __init article_branch_probe_init(void)
{
	void *pages;
	volatile u64 *line_a;
	volatile u64 *line_b;

	pr_info("article_probe: init calib=%d trials=%d rounds=%d btb_probe_reps=%d cpu=%u\n",
		calib, trials, rounds, btb_probe_reps, raw_smp_processor_id());

	pages = (void *)__get_free_pages(GFP_KERNEL | __GFP_ZERO, 1);
	if (!pages)
		return -ENOMEM;

	line_a = (volatile u64 *)((char *)pages + 0x40);
	line_b = (volatile u64 *)((char *)pages + 0x1040);
	*line_a = 0x1111111111111111ULL;
	*line_b = 0x2222222222222222ULL;

	pr_info("article_probe: line_a=%px low_set=%lu line_b=%px low_set=%lu\n",
		line_a, (((unsigned long)line_a) >> 6) & 0x3fUL,
		line_b, (((unsigned long)line_b) >> 6) & 0x3fUL);

	run_all_rounds(line_a, line_b);

	free_pages((unsigned long)pages, 1);
	return 0;
}

static void __exit article_branch_probe_exit(void)
{
	pr_info("article_probe: exit sink=%llu\n", sink);
}

module_init(article_branch_probe_init);
module_exit(article_branch_probe_exit);
