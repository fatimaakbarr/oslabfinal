#define _GNU_SOURCE
#include <errno.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

#include "group.h"
#include "group_syscalls.h"
#include "syscall_numbers.h"

int main(void)
{
	struct group_process_info self;
	struct group_process_info by_pid;
	struct group_settings group;
	int nice_value;

	if (syscall(GROUP_NR_SELF, &self) || syscall(GROUP_NR_SETTINGS, &group) ||
	    syscall(GROUP_NR_PROCESS, getpid(), &by_pid)) {
		perror("group system calls");
		return EXIT_FAILURE;
	}
	errno = 0;
	nice_value = getpriority(PRIO_PROCESS, 0);
	if (errno || self.pid != getpid() || self.tgid != getpid() ||
	    self.nice != nice_value || self.policy != (unsigned int)sched_getscheduler(0) ||
	    memcmp(&self, &by_pid, sizeof(self)) || group.number != GROUP_NUMBER ||
	    group.rr_milliseconds != GROUP_RR_MS || group.memory_mib != GROUP_MEMORY_MIB ||
	    group.buffer_bytes != GROUP_DEVICE_CAPACITY || strcmp(group.os_name, GROUP_OS_NAME)) {
		fprintf(stderr, "System calls returned unexpected values\n");
		return EXIT_FAILURE;
	}
	if (syscall(GROUP_NR_SELF, NULL) != -1 || errno != EFAULT ||
	    syscall(GROUP_NR_SETTINGS, NULL) != -1 || errno != EFAULT ||
	    syscall(GROUP_NR_PROCESS, 0, &by_pid) != -1 || errno != EINVAL) {
		fprintf(stderr, "Unexpected system-call error codes\n");
		return EXIT_FAILURE;
	}
	printf("pid=%d tgid=%d nice=%d policy=%u name=%s\n", self.pid, self.tgid,
	       self.nice, self.policy, self.name);
	printf("group=%u os=%s rr_ms=%u threshold_mib=%u buffer_bytes=%u\n",
	       group.number, group.os_name, group.rr_milliseconds, group.memory_mib,
	       group.buffer_bytes);
	puts("System-call value and error checks passed");
	return EXIT_SUCCESS;
}
