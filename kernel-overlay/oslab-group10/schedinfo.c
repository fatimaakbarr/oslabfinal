#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/rcupdate.h>
#include <linux/sched/signal.h>
#include <linux/seq_file.h>

#include "group.h"

static int policy = -1;
module_param(policy, int, 0644);
MODULE_PARM_DESC(policy, "Only show tasks using this policy (-1 for all)");

static struct proc_dir_entry *sched_entry;

static int schedinfo_show(struct seq_file *out, void *unused)
{
	struct task_struct *task;
	int filter = READ_ONCE(policy);

	seq_puts(out, "PID\tNAME\tNICE\tPOLICY\tVOLUNTARY\tINVOLUNTARY\n");
	rcu_read_lock();
	for_each_process(task) {
		unsigned int task_policy = READ_ONCE(task->policy);
		char name[TASK_COMM_LEN];

		if (filter >= 0 && task_policy != filter)
			continue;
		get_task_comm(name, task);
		seq_printf(out, "%d\t%s\t%d\t%u\t%lu\t%lu\n",
			   task_pid_nr(task), name, task_nice(task), task_policy,
			   READ_ONCE(task->nvcsw), READ_ONCE(task->nivcsw));
		if (seq_has_overflowed(out))
			break;
	}
	rcu_read_unlock();
	return 0;
}

static int __init schedinfo_init(void)
{
	sched_entry = proc_create_single(GROUP_SCHED_PROC, 0444, NULL,
					schedinfo_show);
	return sched_entry ? 0 : -ENOMEM;
}

static void __exit schedinfo_exit(void)
{
	proc_remove(sched_entry);
}

module_init(schedinfo_init);
module_exit(schedinfo_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Process scheduling statistics for the OS Lab project");
