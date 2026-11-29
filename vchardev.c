// SPDX-License-Identifier: GPL-2.0
/*
 * vchardev - Simple virtual character device driver (OS CCA Project 28)
 * Creates /dev/vchardev backed by a kernel buffer.
 * User space: open() -> read()/write() -> close()
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/version.h>

#define DEVICE_NAME "vchardev"
#define CLASS_NAME  "vchar"

/* Module parameter: change buffer size at load time (EXPERIMENT) */
static int buffer_size = 1024;
module_param(buffer_size, int, 0444);
MODULE_PARM_DESC(buffer_size, "Size of the device buffer in bytes");

static dev_t dev_num;
static struct cdev vchar_cdev;
static struct class *vchar_class;
static char *kbuf;
static size_t data_len;
static int open_count;
static DEFINE_MUTEX(vchar_lock);

static int vchar_open(struct inode *inode, struct file *filp)
{
	open_count++;
	pr_info("%s: open() called, total opens = %d\n", DEVICE_NAME, open_count);
	return 0;
}

static int vchar_release(struct inode *inode, struct file *filp)
{
	pr_info("%s: release() called\n", DEVICE_NAME);
	return 0;
}

static ssize_t vchar_read(struct file *filp, char __user *ubuf,
			  size_t count, loff_t *off)
{
	ssize_t ret;

	if (mutex_lock_interruptible(&vchar_lock))
		return -ERESTARTSYS;

	if (*off >= data_len) {
		ret = 0;	/* EOF */
		goto out;
	}
	if (*off + count > data_len)
		count = data_len - *off;

	if (copy_to_user(ubuf, kbuf + *off, count)) {
		ret = -EFAULT;
		goto out;
	}
	*off += count;
	ret = count;
	pr_info("%s: read %zu bytes\n", DEVICE_NAME, count);
out:
	mutex_unlock(&vchar_lock);
	return ret;
}

static ssize_t vchar_write(struct file *filp, const char __user *ubuf,
			   size_t count, loff_t *off)
{
	ssize_t ret;

	if (mutex_lock_interruptible(&vchar_lock))
		return -ERESTARTSYS;

	if (count > buffer_size) {
		pr_warn("%s: write truncated (%zu > %d)\n",
			DEVICE_NAME, count, buffer_size);
		count = buffer_size;
	}

	if (copy_from_user(kbuf, ubuf, count)) {
		ret = -EFAULT;
		goto out;
	}
	data_len = count;	/* new write replaces old content */
	*off = 0;
	ret = count;
	pr_info("%s: wrote %zu bytes\n", DEVICE_NAME, count);
out:
	mutex_unlock(&vchar_lock);
	return ret;
}

static const struct file_operations vchar_fops = {
	.owner   = THIS_MODULE,
	.open    = vchar_open,
	.release = vchar_release,
	.read    = vchar_read,
	.write   = vchar_write,
};

static int __init vchar_init(void)
{
	int ret;

	if (buffer_size <= 0 || buffer_size > 1024 * 1024)
		return -EINVAL;

	kbuf = kzalloc(buffer_size, GFP_KERNEL);
	if (!kbuf)
		return -ENOMEM;

	ret = alloc_chrdev_region(&dev_num, 0, 1, DEVICE_NAME);
	if (ret < 0)
		goto err_free;

	cdev_init(&vchar_cdev, &vchar_fops);
	vchar_cdev.owner = THIS_MODULE;
	ret = cdev_add(&vchar_cdev, dev_num, 1);
	if (ret < 0)
		goto err_region;

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 4, 0)
	vchar_class = class_create(CLASS_NAME);
#else
	vchar_class = class_create(THIS_MODULE, CLASS_NAME);
#endif
	if (IS_ERR(vchar_class)) {
		ret = PTR_ERR(vchar_class);
		goto err_cdev;
	}

	if (IS_ERR(device_create(vchar_class, NULL, dev_num, NULL, DEVICE_NAME))) {
		ret = -ENOMEM;
		goto err_class;
	}

	pr_info("%s: loaded, major=%d minor=%d, buffer=%d bytes\n",
		DEVICE_NAME, MAJOR(dev_num), MINOR(dev_num), buffer_size);
	return 0;

err_class:
	class_destroy(vchar_class);
err_cdev:
	cdev_del(&vchar_cdev);
err_region:
	unregister_chrdev_region(dev_num, 1);
err_free:
	kfree(kbuf);
	return ret;
}

static void __exit vchar_exit(void)
{
	device_destroy(vchar_class, dev_num);
	class_destroy(vchar_class);
	cdev_del(&vchar_cdev);
	unregister_chrdev_region(dev_num, 1);
	kfree(kbuf);
	pr_info("%s: unloaded\n", DEVICE_NAME);
}

module_init(vchar_init);
module_exit(vchar_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Team");
MODULE_DESCRIPTION("Simple virtual character device driver");
