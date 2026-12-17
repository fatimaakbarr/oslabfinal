#ifndef GROUP_DEV_IOCTL_H
#define GROUP_DEV_IOCTL_H

#include <linux/ioctl.h>
#include <linux/types.h>

#define GROUP_DEV_CLEAR _IO('g', 0)
#define GROUP_DEV_COUNT _IOR('g', 1, __u32)

#endif
