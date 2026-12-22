// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2018-2020 Oplus. All rights reserved.
 */
#include <linux/kthread.h>
#include <linux/rtc.h>
#include <linux/proc_fs.h>
#include <linux/mutex.h>
#include <linux/version.h>
#if (LINUX_VERSION_CODE < KERNEL_VERSION(5, 4, 0))
#include <uapi/linux/types.h>
#else
#include <uapi/linux/sched/types.h>
#endif
#include <linux/suspend.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <soc/oplus/system/oplus_project.h>
#include <linux/debugfs.h>
#include <linux/regmap.h>
#include <linux/input.h>
#include <linux/input/qpnp-power-on.h>
#include <linux/jiffies.h>
#include <linux/pm_wakeup.h>
#include <linux/reboot.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/workqueue.h>

#define QPNP_PON_KPDPWR_S1_TIMER(pon)		((pon)->base + 0x40)
#define QPNP_PON_KPDPWR_S2_TIMER(pon)		((pon)->base + 0x41)
#define QPNP_PON_KPDPWR_S2_CNTL(pon)		((pon)->base + 0x42)
#define QPNP_PON_KPDPWR_S2_CNTL2(pon)		((pon)->base + 0x43)

#define QPNP_PON_S2_CNTL2_EN			BIT(7)
#define QPNP_PON_S2_CNTL2_DIS			0x0

#define QPNP_PON_S2_CNTL_TYPE_MASK		(0xF)
#define QPNP_PON_S2_CNTL_EN			0x1
#define QPNP_PON_S2_CNTL_DIS			0x7

#define QPNP_PON_S1_TIMER_MASK			(0xF)
#define QPNP_PON_KPDPWR_S1_TIMER_TIME    0xF

#define QPNP_PON_S2_TIMER_MASK			(0x7)
#define QPNP_PON_KPDPWR_S2_TIMER_TIME    0x7

#define SEQ_printf(m, x...)     \
    do {                        \
        if (m)                  \
            seq_printf(m, x);   \
        else                    \
            pr_debug(x);        \
    } while (0)

/**
 * add qpnp-power-on  kpdpwr off/on
 *
**/
static bool pwkpwr_enable;

static ssize_t kpdpwr_proc_write(struct file *filep, const char __user *ubuf,
		size_t cnt,loff_t *data)
{
	struct qpnp_pon *pon = sys_reset_dev;
	char buf[64];
	long val = 0;
	int rc = 0;

	if (cnt >= sizeof(buf)) {
		return -EINVAL;
	}
	if (copy_from_user(&buf, ubuf, cnt)) {
		return -EFAULT;
	}
	buf[cnt] = 0;
	rc = kstrtoul(buf, 0, (unsigned long *)&val);
	if (rc < 0) {
		return rc;
	}
	if(!pon){
		return -EFAULT;
	}
	/*
	 * Keep the PMIC S2 hardware reset disabled on every proc
	 * write. Arming it as a warm reset was tested on this
	 * phone and the hold still came back as a hard reset
	 * cold boot in safe mode with the ramoops marker lost,
	 * so it must not pre-empt the kernel long hold reboot
	 * below or the watchdog panic warm reset.
	 */
	if (val == 1)
	{
		rc = qpnp_pon_masked_write(pon, QPNP_PON_KPDPWR_S2_CNTL2(pon),
				QPNP_PON_S2_CNTL2_EN, QPNP_PON_S2_CNTL2_DIS);
		if (rc)
			dev_err(pon->dev,
					"Unable to write to addr=%x, rc(%d)\n",
					QPNP_PON_KPDPWR_S2_CNTL2(pon), rc);

		rc = qpnp_pon_masked_write(pon, QPNP_PON_KPDPWR_S2_CNTL(pon),
				QPNP_PON_S2_CNTL_TYPE_MASK, QPNP_PON_S2_CNTL_DIS);
		if (rc)
			dev_err(pon->dev,
					"Unable to write to addr=%x, rc(%d)\n",
					QPNP_PON_KPDPWR_S2_CNTL(pon), rc);

		rc = qpnp_pon_masked_write(pon, QPNP_PON_KPDPWR_S1_TIMER(pon),
				QPNP_PON_S1_TIMER_MASK, QPNP_PON_KPDPWR_S1_TIMER_TIME);
		if (rc)
			dev_err(pon->dev,
					"Unable to write to addr=%x, rc(%d)\n",
					QPNP_PON_KPDPWR_S1_TIMER(pon), rc);

		rc = qpnp_pon_masked_write(pon, QPNP_PON_KPDPWR_S2_TIMER(pon),
				QPNP_PON_S2_TIMER_MASK, QPNP_PON_KPDPWR_S2_TIMER_TIME);
		if (rc)
			dev_err(pon->dev,
					"Unable to write to addr=%x, rc(%d)\n",
					QPNP_PON_KPDPWR_S2_TIMER(pon), rc);
		pwkpwr_enable = false;
	}
	if (val == 0)
	{
		rc = qpnp_pon_masked_write(pon, QPNP_PON_KPDPWR_S2_CNTL2(pon),
				QPNP_PON_S2_CNTL2_EN, QPNP_PON_S2_CNTL2_DIS);
		if (rc)
			dev_err(pon->dev,
					"Unable to write to addr=%x, rc(%d)\n",
					QPNP_PON_KPDPWR_S2_CNTL2(pon), rc);

		rc = qpnp_pon_masked_write(pon, QPNP_PON_KPDPWR_S2_CNTL(pon),
				QPNP_PON_S2_CNTL_TYPE_MASK, QPNP_PON_S2_CNTL_DIS);
		if (rc)
			dev_err(pon->dev,
					"Unable to write to addr=%x, rc(%d)\n",
					QPNP_PON_KPDPWR_S2_CNTL(pon), rc);
		pwkpwr_enable = false;
	}
	return cnt;
}

static int kpdpwr_proc_show(struct seq_file *m, void *v)
{
	if (pwkpwr_enable)
		SEQ_printf(m, "Long pwk dump enable\n");
	else
		SEQ_printf(m, "Long pwk dump disable\n");
	return 0;
}

static int kpdpwr_proc_open(struct inode *inode, struct file *file)
{
    return single_open(file, kpdpwr_proc_show, inode->i_private);
}

static struct file_operations kpdpwr_proc_fops = {
	.open 			= kpdpwr_proc_open,
	.read 			= seq_read,
	.write 			= kpdpwr_proc_write,
	.release		= single_release,
};



/*
 * A userspace hang leaves the kernel alive, so no watchdog
 * fires and the only way out is a long power hold. The PMIC
 * S2 hardware reset cannot be that hold on this phone: with
 * its type set to warm reset the hold still returned as a
 * hard reset cold boot in safe mode and the ramoops marker
 * was lost, and the power and volume down combo can never
 * fire because volume down is a SoC GPIO, not the PMIC
 * resin pin. Watch the power key in the kernel instead and
 * take the normal restart path after a ten second hold,
 * which the board force warm reboot setting turns into a
 * warm reset with the ramoops log preserved. A kernel hang
 * is still covered by the watchdog bark panic warm reset.
 * Presses in the first thirty seconds after boot are
 * ignored so holding the key to power the phone on cannot
 * arm a reboot, and releasing the key cancels the work.
 */
#define KPDPWR_LONG_HOLD_SECS	10
#define KPDPWR_BOOT_IGNORE_SECS	30

static struct wakeup_source kpdpwr_wake_source;

static void kpdpwr_long_hold_work(struct work_struct *work)
{
	pr_emerg("kpdpwr: power key held %d seconds, warm reboot\n",
		 KPDPWR_LONG_HOLD_SECS);
	kernel_restart(NULL);
	pr_emerg("kpdpwr: kernel_restart returned\n");
	__pm_relax(&kpdpwr_wake_source);
}
static DECLARE_DELAYED_WORK(kpdpwr_long_hold, kpdpwr_long_hold_work);

static void kpdpwr_input_event(struct input_handle *handle,
			       unsigned int type, unsigned int code,
			       int value)
{
	if (type != EV_KEY || code != KEY_POWER)
		return;

	if (value == 1) {
		if (time_before(jiffies, INITIAL_JIFFIES +
				KPDPWR_BOOT_IGNORE_SECS * HZ))
			return;
		if (schedule_delayed_work(&kpdpwr_long_hold,
				KPDPWR_LONG_HOLD_SECS * HZ))
			__pm_stay_awake(&kpdpwr_wake_source);
	} else if (value == 0) {
		if (cancel_delayed_work(&kpdpwr_long_hold))
			__pm_relax(&kpdpwr_wake_source);
	}
}

static int kpdpwr_input_connect(struct input_handler *handler,
				struct input_dev *dev,
				const struct input_device_id *id)
{
	struct input_handle *handle;
	int rc;

	if (!dev->name || strcmp(dev->name, "qpnp_pon"))
		return -ENODEV;
	if (!test_bit(KEY_POWER, dev->keybit))
		return -ENODEV;

	handle = kzalloc(sizeof(*handle), GFP_KERNEL);
	if (!handle)
		return -ENOMEM;

	handle->dev = dev;
	handle->handler = handler;
	handle->name = "kpdpwr_long_hold";

	rc = input_register_handle(handle);
	if (rc)
		goto err_free;
	rc = input_open_device(handle);
	if (rc)
		goto err_unregister;
	return 0;

err_unregister:
	input_unregister_handle(handle);
err_free:
	kfree(handle);
	return rc;
}

static void kpdpwr_input_disconnect(struct input_handle *handle)
{
	cancel_delayed_work_sync(&kpdpwr_long_hold);
	__pm_relax(&kpdpwr_wake_source);
	input_close_device(handle);
	input_unregister_handle(handle);
	kfree(handle);
}

static const struct input_device_id kpdpwr_input_ids[] = {
	{
		.flags = INPUT_DEVICE_ID_MATCH_EVBIT,
		.evbit = { BIT_MASK(EV_KEY) },
	},
	{ },
};

static struct input_handler kpdpwr_input_handler = {
	.event = kpdpwr_input_event,
	.connect = kpdpwr_input_connect,
	.disconnect = kpdpwr_input_disconnect,
	.name = "kpdpwr_long_hold",
	.id_table = kpdpwr_input_ids,
};

void kpdpwr_init(struct qpnp_pon *pon, bool sys_reset)
{
	struct proc_dir_entry *pe;
	if (!sys_reset)
		return;
	if (!pon){
		pr_err("%s: pon invalid!\n", __func__);
		return;
	}

	pe = proc_create("kpdpwr", 0664, NULL, &kpdpwr_proc_fops);
	if (!pe) {
		pr_err("kpdpwr:Failed to register kpdpwr interface\n");
		return;
	}

	wakeup_source_init(&kpdpwr_wake_source, "kpdpwr_long_hold");
	if (input_register_handler(&kpdpwr_input_handler))
		pr_err("kpdpwr:Failed to register long hold handler\n");
}
EXPORT_SYMBOL(kpdpwr_init);
