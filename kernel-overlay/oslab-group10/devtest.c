#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include "group.h"
#include "group_dev_ioctl.h"

static void fail(const char *operation)
{
	perror(operation);
	exit(EXIT_FAILURE);
}

static pid_t writer(int gate[2], int fd, char marker, size_t length)
{
	char payload[GROUP_DEVICE_CAPACITY];
	char start;
	pid_t pid = fork();

	if (pid < 0)
		fail("fork");
	if (pid)
		return pid;
	close(gate[1]);
	if (read(gate[0], &start, 1) != 1)
		_exit(EXIT_FAILURE);
	memset(payload, marker, length);
	if (write(fd, payload, length) != (ssize_t)length)
		_exit(EXIT_FAILURE);
	_exit(EXIT_SUCCESS);
}

static void check_writer(pid_t pid)
{
	int status;

	if (waitpid(pid, &status, 0) < 0)
		fail("waitpid");
	if (!WIFEXITED(status) || WEXITSTATUS(status)) {
		fprintf(stderr, "Writer %ld failed\n", (long)pid);
		exit(EXIT_FAILURE);
	}
}

int main(void)
{
	const size_t half = GROUP_DEVICE_CAPACITY / 2;
	char result[GROUP_DEVICE_CAPACITY];
	__u32 count;
	int gate[2];
	pid_t first;
	pid_t second;
	int fd = open("/dev/" GROUP_DEVICE_NAME, O_RDWR | O_NONBLOCK);

	if (fd < 0)
		fail("open device");
	if (ioctl(fd, GROUP_DEV_CLEAR) || pipe(gate))
		fail("clear device or create gate");
	first = writer(gate, fd, 'A', half);
	second = writer(gate, fd, 'B', half);
	close(gate[0]);
	if (write(gate[1], "!!", 2) != 2)
		fail("release writers");
	close(gate[1]);
	check_writer(first);
	check_writer(second);

	if (ioctl(fd, GROUP_DEV_COUNT, &count))
		fail("query byte count");
	if (count != sizeof(result) || write(fd, "!", 1) != -1 || errno != ENOSPC ||
	    read(fd, result, sizeof(result)) != sizeof(result)) {
		fprintf(stderr, "Device did not preserve the full buffer\n");
		return EXIT_FAILURE;
	}
	if ((result[0] != 'A' && result[0] != 'B') || result[0] == result[half]) {
		fprintf(stderr, "Both writer records were not present\n");
		return EXIT_FAILURE;
	}
	for (size_t i = 0; i < half; i++) {
		if (result[i] != result[0] || result[i + half] != result[half] ||
		    result[half] != ('A' + 'B' - result[0])) {
			fprintf(stderr, "Writer records were corrupted or interleaved\n");
			return EXIT_FAILURE;
		}
	}
	if (write(fd, "clear me", 8) != 8 || ioctl(fd, GROUP_DEV_CLEAR) ||
	    ioctl(fd, GROUP_DEV_COUNT, &count) || count ||
	    read(fd, result, sizeof(result)) != -1 || errno != EAGAIN) {
		fprintf(stderr, "Clear or empty-buffer behavior failed\n");
		return EXIT_FAILURE;
	}
	printf("Two writers preserved %zu bytes each (%c then %c)\n",
	       half, result[0], result[half]);
	puts("Capacity, count, clear, and nonblocking read checks passed");
	close(fd);
	return EXIT_SUCCESS;
}
