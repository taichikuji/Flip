// SPDX-License-Identifier: GPL-2.0
#include <linux/clk.h>
#include <linux/clk-provider.h>
#include <linux/errno.h>
#include <linux/kobject.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/sysfs.h>
#include <dt-bindings/clock/suniv-ccu-f1c100s.h>
#include "cpu-clock-rates.h"

static struct clk *cpu, *cpu_pll;
static struct kobject *clock_dir;
static unsigned long saved_hz;
static DEFINE_MUTEX(clock_lock);

static int validate_rate(unsigned long hz)
{
	/* Touch only the CPU PLL. The Suniv CCU bypasses and restores
	 * the CPU mux while the PLL re-locks. Never change its parent here.
	 */
	if (!clk_is_match(clk_get_parent(cpu), cpu_pll))
		return -ENODEV;
	return clk_round_rate(cpu_pll, hz) == hz ? 0 : -EINVAL;
}

static int change_rate(unsigned long hz)
{
	int ret = validate_rate(hz);

	if (!ret)
		ret = clk_set_rate(cpu_pll, hz);
	return ret ?: (clk_get_rate(cpu) == hz ? 0 : -EIO);
}

/* A nonzero request starts one lease; zero ends it and restores the snapshot. */
static ssize_t rate_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%lu\n", clk_get_rate(cpu));
}

static ssize_t rate_store(struct kobject *kobj, struct kobj_attribute *attr,
			  const char *buf, size_t count)
{
	unsigned int mhz;
	int ret = kstrtouint(buf, 10, &mhz);

	if (ret || (mhz && !flip_cpu_supported(mhz)))
		return -EINVAL;

	mutex_lock(&clock_lock);
	if (!mhz) {
		ret = saved_hz ? change_rate(saved_hz) : 0;
		if (!ret)
			saved_hz = 0;
	} else if (saved_hz) {
		ret = -EBUSY;
	} else {
		/* Do not change a clock whose original value cannot be restored. */
		unsigned long initial = clk_get_rate(cpu), target = mhz * 1000000UL;

		ret = initial ? validate_rate(initial) : -EINVAL;
		if (!ret)
			ret = validate_rate(target);
		if (!ret) {
			saved_hz = initial;
			ret = change_rate(target);
			if (ret && !change_rate(initial))
				saved_hz = 0;
		}
	}
	mutex_unlock(&clock_lock);
	return ret ? ret : (ssize_t)count;
}
static struct kobj_attribute rate_attr = __ATTR(rate, 0644, rate_show, rate_store);

static int __init flip_clock_init(void)
{
	struct of_phandle_args spec = { .args_count = 1, .args = { CLK_CPU } };
	const char *model;
	int ret;

	/* Do not expose experimental rates on unrelated F1C100s boards. */
	if (!of_machine_is_compatible("allwinner,suniv-f1c100s") ||
	    of_property_read_string(of_root, "model", &model) ||
	    strcmp(model, "Miyoo Handheld"))
		return -ENODEV;
	spec.np = of_find_compatible_node(NULL, NULL, "allwinner,suniv-f1c100s-ccu");
	if (!spec.np)
		return -ENODEV;
	cpu = of_clk_get_from_provider(&spec);
	of_node_put(spec.np);
	if (IS_ERR(cpu))
		return PTR_ERR(cpu);

	/* The parent handle is borrowed from the pinned, built-in CCU. */
	cpu_pll = clk_get_parent(cpu);
	if (IS_ERR_OR_NULL(cpu_pll) || strcmp(__clk_get_name(cpu_pll), "pll-cpu")) {
		clk_put(cpu);
		return -ENODEV;
	}
	clock_dir = kobject_create_and_add("flip_cpu_clock", kernel_kobj);
	ret = clock_dir ? sysfs_create_file(clock_dir, &rate_attr.attr) : -ENOMEM;
	if (ret) {
		kobject_put(clock_dir);
		clk_put(cpu);
	}
	return ret;
}

static void __exit flip_clock_exit(void)
{
	sysfs_remove_file(clock_dir, &rate_attr.attr);
	if (saved_hz && change_rate(saved_hz))
		pr_err("flip-cpu-clock: cannot restore CPU clock\n");
	kobject_put(clock_dir);
	clk_put(cpu);
}

module_init(flip_clock_init);
module_exit(flip_clock_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Temporary original V90 game clock using the Suniv CCU");
