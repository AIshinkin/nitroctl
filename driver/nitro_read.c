// SPDX-License-Identifier: GPL-2.0
// Read-only Acer Gaming WMI probe for AN517-41. No EC writes or fan setters.
#include <linux/acpi.h>
#include <linux/dmi.h>
#include <linux/module.h>
#include <linux/wmi.h>
#include <linux/unaligned.h>

static DEFINE_MUTEX(sensor_lock);

static ssize_t read_sensor(struct device *dev, u8 index, char *buf)
{
    __le32 query = cpu_to_le32(1 | ((u32)index << 8));
    struct acpi_buffer in = { sizeof(query), &query };
    struct acpi_buffer out = { ACPI_ALLOCATE_BUFFER, NULL };
    union acpi_object *reply;
    acpi_status status;
    int value = -EIO;

    mutex_lock(&sensor_lock);
    status = wmidev_evaluate_method(to_wmi_device(dev), 0, 5, &in, &out);
    mutex_unlock(&sensor_lock);
    reply = out.pointer;
    if (ACPI_SUCCESS(status) && reply) {
        if (reply->type == ACPI_TYPE_BUFFER && reply->buffer.length >= 3 &&
            reply->buffer.pointer && !reply->buffer.pointer[0])
            value = get_unaligned_le16(reply->buffer.pointer + 1);
        else if (reply->type == ACPI_TYPE_INTEGER && !(reply->integer.value & 255))
            value = (reply->integer.value >> 8) & 65535;
    }
    kfree(reply);
    if (value < 0 || value > (index == 1 ? 120 : 12000))
        return -EIO;
    return sysfs_emit(buf, "%d\n", value);
}

#define SENSOR(name, index) \
static ssize_t name##_show(struct device *dev, struct device_attribute *attr, char *buf) \
{ return read_sensor(dev, index, buf); } \
static DEVICE_ATTR_RO(name)

SENSOR(cpu_rpm, 2);
SENSOR(gpu_rpm, 6);
SENSOR(cpu_degrees, 1);

static struct attribute *nitro_attrs[] = {
    &dev_attr_cpu_rpm.attr, &dev_attr_gpu_rpm.attr, &dev_attr_cpu_degrees.attr, NULL
};
static const struct attribute_group nitro_group = { .attrs = nitro_attrs };

static int nitro_probe(struct wmi_device *dev, const void *context)
{
    if (!dmi_match(DMI_SYS_VENDOR, "Acer") ||
        !dmi_match(DMI_PRODUCT_NAME, "Nitro AN517-41") ||
        !wmidev_instance_count(dev))
        return -ENODEV;
    return devm_device_add_group(&dev->dev, &nitro_group);
}

static const struct wmi_device_id ids[] = {
    { "7A4DDFE7-5B5D-40B4-8595-4408E0CC7F56", NULL }, {}
};
static struct wmi_driver nitro_driver = {
    .driver = { .name = "nitro_read" },
    .id_table = ids,
    .probe = nitro_probe,
    .no_singleton = true,
};
module_wmi_driver(nitro_driver);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Read-only AN517-41 fan tachometers");
