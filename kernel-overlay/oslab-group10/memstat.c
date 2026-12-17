#include <linux/mm.h>
#include <linux/module.h>
#include <linux/pid.h>
#include <linux/proc_fs.h>
#include <linux/sched/mm.h>
#include <linux/sched/task.h>
#include <linux/seq_file.h>
#include <linux/sizes.h>

#include "group.h"

static unsigned int threshold_mib = GROUP_MEMORY_MIB;
module_param(threshold_mib, uint, 0644);
MODULE_PARM_DESC(threshold_mib, "Warn above this resident memory size in MiB");

static int selected_pid;
static struct proc_dir_entry *mem_entry;

static int memstat_show(struct seq_file *out, void *unused)
{
	int nr = READ_ONCE(selected_pid);
	struct sysinfo info;
	struct task_struct *task;
	struct mm_struct *mm;
	struct pid *pid;
	unsigned long rss;
	unsigned int threshold;

	si_meminfo(&info);
	seq_printf(out, "total_ram_kib %llu\nfree_ram_kib %llu\n",
		   ((u64)info.totalram * info.mem_unit) / SZ_1K,
		   ((u64)info.freeram * info.mem_unit) / SZ_1K);
	if (!nr)
		return 0;

	pid = find_get_pid(nr);
	if (!pid)
		goto unavailable;
	task = get_pid_task(pid, PIDTYPE_PID);
	put_pid(pid);
	if (!task)
		goto unavailable;
	mm = get_task_mm(task);
	if (!mm) {
		put_task_struct(task);
		goto unavailable;
	}

	mmap_read_lock(mm);
	rss = get_mm_rss(mm);
	seq_printf(out, "pid %d\nvirtual_kib %llu\nresident_pages %lu\n"
		   "resident_kib %llu\nmemory_areas %d\nminor_faults %lu\n"
		   "major_faults %lu\n", nr,
		   ((u64)mm->total_vm * PAGE_SIZE) / SZ_1K, rss,
		   ((u64)rss * PAGE_SIZE) / SZ_1K, mm->map_count,
		   READ_ONCE(task->min_flt), READ_ONCE(task->maj_flt));
	{
		struct vm_area_struct *vma;
		VMA_ITERATOR(iterator, mm, 0);

		seq_puts(out, "ADDRESS_RANGE PERMISSIONS\n");
		for_each_vma(iterator, vma) {
			vm_flags_t flags = vma->vm_flags;

			seq_printf(out, "%lx-%lx %c%c%c%c\n", vma->vm_start,
				   vma->vm_end, flags & VM_READ ? 'r' : '-',
				   flags & VM_WRITE ? 'w' : '-',
				   flags & VM_EXEC ? 'x' : '-',
				   flags & VM_MAYSHARE ? 's' : 'p');
			if (seq_has_overflowed(out))
				break;
		}
	}
	mmap_read_unlock(mm);
	mmput(mm);
	put_task_struct(task);

	threshold = READ_ONCE(threshold_mib);
	if ((u64)rss * PAGE_SIZE > (u64)threshold * SZ_1M)
		pr_warn_ratelimited(GROUP_MEMORY_PROC ": PID %d exceeds %u MiB RSS (%lu pages)\n",
				    nr, threshold, rss);
	return 0;

unavailable:
	seq_printf(out, "pid %d unavailable\n", nr);
	return 0;
}

static int memstat_open(struct inode *inode, struct file *file)
{
	return single_open(file, memstat_show, NULL);
}

static ssize_t memstat_write(struct file *file, const char __user *input,
			     size_t length, loff_t *offset)
{
	int nr;
	int ret;

	if (!length || length > 16)
		return -EINVAL;
	ret = kstrtoint_from_user(input, length, 10, &nr);
	if (ret)
		return ret;
	if (nr < 0)
		return -EINVAL;
	WRITE_ONCE(selected_pid, nr);
	return length;
}

static const struct proc_ops memstat_ops = {
	.proc_open = memstat_open,
	.proc_read = seq_read,
	.proc_write = memstat_write,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};

static int __init memstat_init(void)
{
	mem_entry = proc_create(GROUP_MEMORY_PROC, 0600, NULL, &memstat_ops);
	return mem_entry ? 0 : -ENOMEM;
}

static void __exit memstat_exit(void)
{
	proc_remove(mem_entry);
}

module_init(memstat_init);
module_exit(memstat_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("System RAM and per-process memory statistics");
