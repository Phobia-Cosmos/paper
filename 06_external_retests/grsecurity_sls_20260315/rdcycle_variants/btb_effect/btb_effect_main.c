#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/preempt.h>
#include <linux/irqflags.h>
#include <linux/math64.h>
#include <linux/types.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("OpenAI");
MODULE_DESCRIPTION("C910 BTB effect probe with unique-PC jump thrash vs controls");

static int rounds = 20;
module_param(rounds, int, 0644);
static int train_reps = 4096;
module_param(train_reps, int, 0644);
static int measure_reps = 262144;
module_param(measure_reps, int, 0644);
static int samepc_reps = 2048;
module_param(samepc_reps, int, 0644);
static int nop_reps = 1;
module_param(nop_reps, int, 0644);
static int unique_reps = 1;
module_param(unique_reps, int, 0644);

extern u64 victim_stub(u64 x);
extern u64 samepc_stub(u64 x);
extern void unique_pc_thrash(void);
extern void nop_thrash(void);

static void disturb_nop(int reps)
{
	int i;
	for (i = 0; i < reps; i++)
		nop_thrash();
}

static void disturb_unique(int reps)
{
	int i;
	for (i = 0; i < reps; i++)
		unique_pc_thrash();
}

static volatile u64 sink;

static inline u64 rdcycle64(void)
{
	u64 v;
	asm volatile("rdcycle %0" : "=r"(v));
	return v;
}

static void train_victim(int reps)
{
	u64 x = sink + 1;
	int i;

	for (i = 0; i < reps; i++)
		x = victim_stub(x);
	sink = x;
}

static void disturb_samepc(int reps)
{
	u64 x = sink + 3;
	int i;

	for (i = 0; i < reps; i++)
		x = samepc_stub(x);
	sink = x;
}

static u64 measure_victim(int reps)
{
	u64 x = sink + 5;
	u64 t0, t1;
	int i;

	t0 = rdcycle64();
	for (i = 0; i < reps; i++)
		x = victim_stub(x);
	t1 = rdcycle64();
	sink = x;
	return t1 - t0;
}

static void print_per_call(const char *tag, u64 total)
{
	u64 x1000 = div64_u64(total * 1000ULL, measure_reps);
	pr_info("btb_effect: %s total=%llu per_call=%llu.%03llu\n",
		tag, total, x1000 / 1000ULL, x1000 % 1000ULL);
}

static int __init btb_effect_init(void)
{
	u64 sum_base = 0, sum_same = 0, sum_nop = 0, sum_unique = 0;
	int r;

	pr_info("btb_effect: init rounds=%d train_reps=%d measure_reps=%d samepc_reps=%d nop_reps=%d unique_reps=%d cpu=%u\n",
		rounds, train_reps, measure_reps, samepc_reps, nop_reps, unique_reps, raw_smp_processor_id());

	for (r = 0; r < rounds; r++) {
		unsigned long flags;
		u64 base, same, nop, uniq;

		preempt_disable();
		local_irq_save(flags);

		train_victim(train_reps);
		base = measure_victim(measure_reps);

		train_victim(train_reps);
		disturb_samepc(samepc_reps);
		same = measure_victim(measure_reps);

		train_victim(train_reps);
		disturb_nop(nop_reps);
		nop = measure_victim(measure_reps);

		train_victim(train_reps);
		disturb_unique(unique_reps);
		uniq = measure_victim(measure_reps);

		local_irq_restore(flags);
		preempt_enable();

		sum_base += base;
		sum_same += same;
		sum_nop += nop;
		sum_unique += uniq;

		pr_info("btb_effect: round=%d\n", r);
		print_per_call("baseline", base);
		print_per_call("after_samepc", same);
		print_per_call("after_nop", nop);
		print_per_call("after_unique", uniq);
		pr_info("btb_effect: delta_same=%lld delta_nop=%lld delta_unique=%lld\n",
			(s64)same - (s64)base,
			(s64)nop - (s64)base,
			(s64)uniq - (s64)base);
	}

	pr_info("btb_effect: aggregate\n");
	print_per_call("baseline_mean", div64_u64(sum_base, rounds));
	print_per_call("after_samepc_mean", div64_u64(sum_same, rounds));
	print_per_call("after_nop_mean", div64_u64(sum_nop, rounds));
	print_per_call("after_unique_mean", div64_u64(sum_unique, rounds));
	pr_info("btb_effect: aggregate_delta_same=%lld aggregate_delta_nop=%lld aggregate_delta_unique=%lld\n",
		(s64)div64_u64(sum_same, rounds) - (s64)div64_u64(sum_base, rounds),
		(s64)div64_u64(sum_nop, rounds) - (s64)div64_u64(sum_base, rounds),
		(s64)div64_u64(sum_unique, rounds) - (s64)div64_u64(sum_base, rounds));

	return 0;
}

static void __exit btb_effect_exit(void)
{
	pr_info("btb_effect: exit sink=%llu\n", sink);
}

module_init(btb_effect_init);
module_exit(btb_effect_exit);
