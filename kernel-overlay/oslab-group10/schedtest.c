#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

struct result {
	long long cpu_ns;
	long long interval_ns;
};

static void die(const char *operation)
{
	perror(operation);
	exit(EXIT_FAILURE);
}

static long long to_ns(struct timespec time)
{
	return time.tv_sec * 1000000000LL + time.tv_nsec;
}

static long long now(clockid_t clock)
{
	struct timespec time;

	if (clock_gettime(clock, &time))
		die("clock_gettime");
	return to_ns(time);
}

static pid_t worker(int cpu, int policy, int value, int gate[2], int ready[2],
		    int report[2])
{
	struct sched_param parameter = { .sched_priority = value };
	struct timespec interval;
	struct result result = {0};
	long long end;
	long long started;
	cpu_set_t cpus;
	pid_t pid = fork();

	if (pid < 0)
		die("fork");
	if (pid)
		return pid;
	close(gate[1]);
	close(ready[0]);
	close(report[0]);
	CPU_ZERO(&cpus);
	CPU_SET(cpu, &cpus);
	if (sched_setaffinity(0, sizeof(cpus), &cpus))
		die("sched_setaffinity");
	if (policy == SCHED_RR) {
		if (sched_setscheduler(0, policy, &parameter) || sched_rr_get_interval(0, &interval))
			die("SCHED_RR requires CAP_SYS_NICE");
		result.interval_ns = to_ns(interval);
	} else if (setpriority(PRIO_PROCESS, 0, value)) {
		die("setpriority");
	}
	if (write(ready[1], "!", 1) != 1)
		die("signal worker ready");
	close(ready[1]);
	if (read(gate[0], &end, sizeof(end)) != sizeof(end))
		die("read start time");
	started = now(CLOCK_PROCESS_CPUTIME_ID);
	while (now(CLOCK_MONOTONIC) < end)
		;
	result.cpu_ns = now(CLOCK_PROCESS_CPUTIME_ID) - started;
	if (write(report[1], &result, sizeof(result)) != sizeof(result))
		die("write CPU time");
	_exit(EXIT_SUCCESS);
}

static void compare(int cpu, int policy, int left, int right)
{
	int values[2] = {left, right};
	struct result results[2];
	int report[2][2];
	int gate[2];
	int ready[2];
	char marker;
	long long deadlines[2];
	pid_t pids[2];
	long long total;

	if (pipe(gate) || pipe(ready))
		die("pipe");
	for (int i = 0; i < 2; i++) {
		if (pipe(report[i]))
			die("pipe");
		pids[i] = worker(cpu, policy, values[i], gate, ready, report[i]);
		close(report[i][1]);
	}
	close(gate[0]);
	close(ready[1]);
	for (int i = 0; i < 2; i++)
		if (read(ready[0], &marker, 1) != 1) {
			fputs("A worker failed before the start gate\n", stderr);
			exit(EXIT_FAILURE);
		}
	close(ready[0]);
	deadlines[0] = now(CLOCK_MONOTONIC) + 2000000000LL;
	deadlines[1] = deadlines[0];
	if (write(gate[1], deadlines, sizeof(deadlines)) != sizeof(deadlines))
		die("start workers");
	close(gate[1]);
	for (int i = 0; i < 2; i++) {
		int status;

		if (waitpid(pids[i], &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) ||
		    read(report[i][0], &results[i], sizeof(results[i])) != sizeof(results[i])) {
			fprintf(stderr, "Worker with setting %d failed\n", values[i]);
			exit(EXIT_FAILURE);
		}
		close(report[i][0]);
	}
	total = results[0].cpu_ns + results[1].cpu_ns;
	if (!total) {
		fputs("No worker CPU time measured\n", stderr);
		exit(EXIT_FAILURE);
	}
	for (int i = 0; i < 2; i++) {
		printf("%-11s %-8s %2d  CPU %.3f s  share %5.1f%%",
		       policy == SCHED_RR ? "SCHED_RR" : "SCHED_OTHER",
		       policy == SCHED_RR ? "priority" : "nice", values[i],
		       results[i].cpu_ns / 1e9, 100.0 * results[i].cpu_ns / total);
		if (policy == SCHED_RR)
			printf("  interval %.1f ms", results[i].interval_ns / 1e6);
		putchar('\n');
	}
}

int main(void)
{
	cpu_set_t allowed;
	int cpu;

	if (sched_getaffinity(0, sizeof(allowed), &allowed))
		die("sched_getaffinity");
	for (cpu = 0; cpu < CPU_SETSIZE && !CPU_ISSET(cpu, &allowed); cpu++)
		;
	if (cpu == CPU_SETSIZE)
		return EXIT_FAILURE;
	printf("CPU %d, 2-second measurement per pair\n", cpu);
	compare(cpu, SCHED_OTHER, 0, 10);
	compare(cpu, SCHED_RR, 10, 10);
	compare(cpu, SCHED_RR, 5, 15);
	return EXIT_SUCCESS;
}
