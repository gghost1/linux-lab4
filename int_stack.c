#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/rwsem.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#include "int_stack.h"

static dev_t int_stack_dev;
static struct cdev int_stack_cdev;
static struct class *int_stack_class;

static int *stack_data;
static size_t stack_size;
static size_t stack_capacity;
static DECLARE_RWSEM(stack_sem);

static char *int_stack_devnode(struct device *dev, umode_t *mode)
{
	if (mode)
		*mode = 0666;

	return NULL;
}

static int int_stack_open(struct inode *inode, struct file *file)
{
	return 0;
}

static int int_stack_release(struct inode *inode, struct file *file)
{
	return 0;
}

static ssize_t int_stack_read(struct file *file, char __user *buf, size_t count,
			      loff_t *ppos)
{
	int value;

	if (count < sizeof(value))
		return -EINVAL;

	down_write(&stack_sem);
	if (stack_size == 0) {
		up_write(&stack_sem);
		return 0;
	}

	value = stack_data[stack_size - 1];
	if (copy_to_user(buf, &value, sizeof(value))) {
		up_write(&stack_sem);
		return -EFAULT;
	}

	stack_size--;
	up_write(&stack_sem);

	return sizeof(value);
}

static ssize_t int_stack_write(struct file *file, const char __user *buf,
			       size_t count, loff_t *ppos)
{
	int value;

	if (count < sizeof(value))
		return -EINVAL;

	if (copy_from_user(&value, buf, sizeof(value)))
		return -EFAULT;

	down_write(&stack_sem);
	if (stack_size == stack_capacity) {
		up_write(&stack_sem);
		return -ERANGE;
	}

	stack_data[stack_size++] = value;
	up_write(&stack_sem);

	return sizeof(value);
}

static long int_stack_ioctl(struct file *file, unsigned int cmd,
			    unsigned long arg)
{
	int new_capacity;
	int *new_data;

	if (cmd != INT_STACK_IOCTL_SET_SIZE)
		return -ENOTTY;

	if (copy_from_user(&new_capacity, (int __user *)arg,
			   sizeof(new_capacity)))
		return -EFAULT;

	if (new_capacity <= 0)
		return -EINVAL;

	new_data = kmalloc_array(new_capacity, sizeof(*new_data), GFP_KERNEL);
	if (!new_data)
		return -ENOMEM;

	down_write(&stack_sem);
	kfree(stack_data);
	stack_data = new_data;
	stack_capacity = new_capacity;
	stack_size = 0;
	up_write(&stack_sem);

	return 0;
}

static const struct file_operations int_stack_fops = {
	.owner = THIS_MODULE,
	.open = int_stack_open,
	.release = int_stack_release,
	.read = int_stack_read,
	.write = int_stack_write,
	.unlocked_ioctl = int_stack_ioctl,
};

static int __init int_stack_init(void)
{
	int ret;

	ret = alloc_chrdev_region(&int_stack_dev, 0, 1, INT_STACK_DEVICE_NAME);
	if (ret)
		return ret;

	cdev_init(&int_stack_cdev, &int_stack_fops);
	ret = cdev_add(&int_stack_cdev, int_stack_dev, 1);
	if (ret)
		goto unregister_region;

	int_stack_class = class_create(THIS_MODULE, INT_STACK_DEVICE_NAME);
	if (IS_ERR(int_stack_class)) {
		ret = PTR_ERR(int_stack_class);
		goto delete_cdev;
	}

	int_stack_class->devnode = int_stack_devnode;
	if (IS_ERR(device_create(int_stack_class, NULL, int_stack_dev, NULL,
				 INT_STACK_DEVICE_NAME))) {
		ret = -EINVAL;
		goto destroy_class;
	}

	pr_info("int_stack: loaded major=%d minor=%d\n", MAJOR(int_stack_dev),
		MINOR(int_stack_dev));
	return 0;

destroy_class:
	class_destroy(int_stack_class);
delete_cdev:
	cdev_del(&int_stack_cdev);
unregister_region:
	unregister_chrdev_region(int_stack_dev, 1);
	return ret;
}

static void __exit int_stack_exit(void)
{
	device_destroy(int_stack_class, int_stack_dev);
	class_destroy(int_stack_class);
	cdev_del(&int_stack_cdev);
	unregister_chrdev_region(int_stack_dev, 1);

	down_write(&stack_sem);
	kfree(stack_data);
	stack_data = NULL;
	stack_size = 0;
	stack_capacity = 0;
	up_write(&stack_sem);

	pr_info("int_stack: unloaded\n");
}

module_init(int_stack_init);
module_exit(int_stack_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Dmitrii Antipov");
MODULE_DESCRIPTION("Integer stack character device");
