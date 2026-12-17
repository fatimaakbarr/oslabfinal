#include <linux/ptrace.h>
#include <linux/sched.h>
#include <linux/sched/task.h>
#include <linux/syscalls.h>
#include <linux/uaccess.h>
#include <uapi/linux/group10.h>

#include <linux/group10_settings.h>

static long copy_process_info(struct task_struct *task,
			      struct group_process_info __user *result)
{
	struct group_process_info info = {
		.pid = task_pid_vnr(task),
		.tgid = task_tgid_vnr(task),
		.nice = task_nice(task),
		.policy = READ_ONCE(task->policy),
	};
	char name[TASK_COMM_LEN];

	get_task_comm(name, task);
	strscpy(info.name, name, sizeof(info.name));
	return copy_to_user(result, &info, sizeof(info)) ? -EFAULT : 0;
}

SYSCALL_DEFINE1(group10_self, struct group_process_info __user *, result)
{
	return copy_process_info(current, result);
}

SYSCALL_DEFINE1(group10_settings, struct group_settings __user *, result)
{
	const struct group_settings settings = {
		.number = GROUP_NUMBER,
		.rr_milliseconds = GROUP_RR_MS,
		.memory_mib = GROUP_MEMORY_MIB,
		.buffer_bytes = GROUP_DEVICE_CAPACITY,
		.os_name = GROUP_OS_NAME,
	};

	return copy_to_user(result, &settings, sizeof(settings)) ? -EFAULT : 0;
}

SYSCALL_DEFINE2(group10_process, pid_t, nr,
		struct group_process_info __user *, result)
{
	struct task_struct *task;
	long ret;

	if (nr <= 0)
		return -EINVAL;
	task = find_get_task_by_vpid(nr);
	if (!task)
		return -ESRCH;
	if (ptrace_may_access(task, PTRACE_MODE_READ_FSCREDS))
		ret = copy_process_info(task, result);
	else
		ret = -EPERM;
	put_task_struct(task);
	return ret;
}
