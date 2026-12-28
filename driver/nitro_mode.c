// SPDX-License-Identifier: GPL-2.0
// AN517-41 V1.10 only. Fixed two-fan commands, no raw firmware interface.
#include <linux/acpi.h>
#include <linux/dmi.h>
#include <linux/module.h>
#include <linux/workqueue.h>
#include <linux/unaligned.h>
#include <linux/suspend.h>

#define GAMING "7A4DDFE7-5B5D-40B4-8595-4408E0CC7F56"
MODULE_VERSION("2.0");
static bool pending, failed;
static DEFINE_MUTEX(lock);
static void restore(struct work_struct *work);
static DECLARE_DELAYED_WORK(retry_work, restore);

static int command(bool max)
{
    // Acer SetGamingFanBehavior (14), fan bitmap 1|8, modes at bits 16 and 22.
    __le64 data = cpu_to_le64(max ? 0x820009ULL : 0x410009ULL);
    struct acpi_buffer in = { sizeof(data), &data };
    struct acpi_buffer out = { ACPI_ALLOCATE_BUFFER, NULL };
    acpi_status status = wmi_evaluate_method(GAMING, 0, 14, &in, &out);
    union acpi_object *res = out.pointer;
    int rc = -EIO;

    if (ACPI_SUCCESS(status) && res) {
        if (res->type == ACPI_TYPE_INTEGER && !(res->integer.value & 255))
            rc = 0;
        if (res->type == ACPI_TYPE_BUFFER && res->buffer.length &&
            res->buffer.pointer && !res->buffer.pointer[0])
            rc = 0;
    }
    kfree(res);
    return rc;
}

static int automatic(void)
{
    failed = command(false) != 0;
    pending = failed;
    if (failed)
        mod_delayed_work(system_wq, &retry_work, 3 * HZ);
    return failed ? -EIO : 0;
}

static void restore(struct work_struct *work)
{
    mutex_lock(&lock);
    if (pending)
        automatic();
    mutex_unlock(&lock);
}

static int request_mode(bool maximum)
{
    int rc;
    mutex_lock(&lock);
    if (!maximum) {
        rc = automatic();
    } else if (pending || delayed_work_pending(&retry_work)) {
        rc = -EBUSY;
    } else {
        pending = true;
        rc = command(true);
        if (rc)
            automatic();
    }
    mutex_unlock(&lock);
    return rc;
}

static int set_mode(const char *val, const struct kernel_param *kp)
{
    if (!capable(CAP_SYS_ADMIN) || !kp->mod || kp->mod->state != MODULE_STATE_LIVE)
        return -EPERM;
    if (sysfs_streq(val, "auto")) {
        cancel_delayed_work_sync(&retry_work);
        return request_mode(false);
    }
    if (sysfs_streq(val, "max"))
        return request_mode(true);
    return -EINVAL;
}

static int get_mode(char *buf, const struct kernel_param *kp)
{
    int n;
    mutex_lock(&lock);
    n = sysfs_emit(buf, "%s\n", failed ? "retry" : pending ? "max" : "idle");
    mutex_unlock(&lock);
    return n;
}
static const struct kernel_param_ops ops = { .set = set_mode, .get = get_mode };
module_param_cb(mode, &ops, NULL, 0644);

static int sleep_event(struct notifier_block *nb, unsigned long action, void *data)
{
    if (action == PM_SUSPEND_PREPARE || action == PM_HIBERNATION_PREPARE)
        restore(NULL);
    return NOTIFY_OK;
}
static struct notifier_block pm = { .notifier_call = sleep_event };

static int __init start(void)
{
    int rc;
    if (!dmi_match(DMI_SYS_VENDOR, "Acer") ||
        !dmi_match(DMI_PRODUCT_NAME, "Nitro AN517-41") ||
        !dmi_match(DMI_BIOS_VERSION, "V1.10") || !wmi_has_guid(GAMING))
        return -ENODEV;
    rc = register_pm_notifier(&pm);
    if (rc) return rc;
    return 0;
}

static void __exit stop(void)
{
    unregister_pm_notifier(&pm);
    cancel_delayed_work_sync(&retry_work);
    if (pending && command(false))
        pr_err("nitro_mode: Auto failed on unload\n");
}
module_init(start);
module_exit(stop);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Manual maximum cooling on Nitro AN517-41");
