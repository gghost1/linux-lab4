#ifndef INT_STACK_H
#define INT_STACK_H

#ifdef __KERNEL__
#include <linux/ioctl.h>
#else
#include <sys/ioctl.h>
#endif

#define INT_STACK_DEVICE_NAME "int_stack"
#define INT_STACK_DEVICE_PATH "/dev/int_stack"

#define INT_STACK_IOC_MAGIC 's'
#define INT_STACK_IOCTL_SET_SIZE _IOW(INT_STACK_IOC_MAGIC, 1, int)

#endif
