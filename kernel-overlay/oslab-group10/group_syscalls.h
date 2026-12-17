#ifndef FATIMA_GROUP_SYSCALLS_H
#define FATIMA_GROUP_SYSCALLS_H

#include <linux/types.h>

struct group_process_info {
	__s32 pid;
	__s32 tgid;
	__s32 nice;
	__u32 policy;
	char name[16];
};

struct group_settings {
	__u32 number;
	__u32 rr_milliseconds;
	__u32 memory_mib;
	__u32 buffer_bytes;
	char os_name[32];
};

#endif
