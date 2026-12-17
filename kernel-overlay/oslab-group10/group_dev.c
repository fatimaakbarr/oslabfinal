#include <linux/atomic.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

#include "group.h"
#include "group_dev_ioctl.h"

static DEFINE_MUTEX(buffer_lock);
static DECLARE_WAIT_QUEUE_HEAD(data_ready);
static unsigned char data[GROUP_DEVICE_CAPACITY];
static size_t used;
static atomic64_t opens;
static atomic64_t bytes_read;
static atomic64_t bytes_written;
static struct proc_dir_entry *stats_entry;

static int group_open(struct inode *inode, struct file *file)
{
	int ret = nonseekable_open(inode, file);

	if (!ret)
		atomic64_inc(&opens);
	return ret;
}

static int group_release(struct inode *inode, struct file *file)
{
	return 0;
}

static ssize_t group_read(struct file *file, char __user *destination,
			  size_t count, loff_t *offset)
{
	size_t copied;
	int ret;

	if (!count)
		return 0;
	for (;;) {
		ret = mutex_lock_interruptible(&buffer_lock);
		if (ret)
			return ret;
		if (used)
			break;
		mutex_unlock(&buffer_lock);
		if (file->f_flags & O_NONBLOCK)
			return -EAGAIN;
		ret = wait_event_interruptible(data_ready, READ_ONCE(used) != 0);
		if (ret)
			return ret;
	}

	count = min(count, used);
	copied = count - copy_to_user(destination, data, count);
	memmove(data, data + copied, used - copied);
	WRITE_ONCE(used, used - copied);
	atomic64_add(copied, &bytes_read);
	mutex_unlock(&buffer_lock);
	return copied ? (ssize_t)copied : -EFAULT;
}

static ssize_t group_write(struct file *file, const char __user *source,
			   size_t count, loff_t *offset)
{
	size_t copied;
	int ret;

	if (!count)
		return 0;
	ret = mutex_lock_interruptible(&buffer_lock);
	if (ret)
		return ret;
	count = min(count, sizeof(data) - used);
	if (!count) {
		mutex_unlock(&buffer_lock);
		return -ENOSPC;
	}
	copied = count - copy_from_user(data + used, source, count);
	WRITE_ONCE(used, used + copied);
	atomic64_add(copied, &bytes_written);
	mutex_unlock(&buffer_lock);
	if (!copied)
		return -EFAULT;
	wake_up_interruptible(&data_ready);
	return copied;
}

static long group_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	__u32 count;

	switch (cmd) {
	case GROUP_DEV_CLEAR:
		mutex_lock(&buffer_lock);
		WRITE_ONCE(used, 0);
		mutex_unlock(&buffer_lock);
		return 0;
	case GROUP_DEV_COUNT:
		mutex_lock(&buffer_lock);
		count = used;
		mutex_unlock(&buffer_lock);
		return put_user(count, (__u32 __user *)arg);
	default:
		return -ENOTTY;
	}
}

static const struct file_operations group_fops = {
	.owner = THIS_MODULE,
	.open = group_open,
	.release = group_release,
	.read = group_read,
	.write = group_write,
	.unlocked_ioctl = group_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = compat_ptr_ioctl,
#endif
};

static struct miscdevice group_device = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = GROUP_DEVICE_NAME,
	.fops = &group_fops,
	.mode = 0600,
};

static int stats_show(struct seq_file *out, void *unused)
{
	seq_printf(out, "opens %lld\nbytes_read %lld\nbytes_written %lld\n",
		   atomic64_read(&opens), atomic64_read(&bytes_read),
		   atomic64_read(&bytes_written));
	return 0;
}

static int __init group_device_init(void)
{
	int ret = misc_register(&group_device);

	if (ret)
		return ret;
	stats_entry = proc_create_single(GROUP_DEVICE_NAME "_stats", 0444,
					NULL, stats_show);
	if (!stats_entry) {
		misc_deregister(&group_device);
		return -ENOMEM;
	}
	return 0;
}

static void __exit group_device_exit(void)
{
	proc_remove(stats_entry);
	misc_deregister(&group_device);
}

module_init(group_device_init);
module_exit(group_device_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Group 10 character device with a synchronized byte buffer");
