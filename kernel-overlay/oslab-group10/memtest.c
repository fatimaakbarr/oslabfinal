#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#include "group.h"

#define MIB (1024UL * 1024UL)
#define PROC_PATH "/proc/" GROUP_MEMORY_PROC

static unsigned long snapshot(unsigned int mib)
{
	char line[256];
	unsigned long pages = 0;
	FILE *stats = fopen(PROC_PATH, "r");

	if (!stats) {
		perror("read " PROC_PATH);
		exit(EXIT_FAILURE);
	}
	printf("Touched %u MiB\n", mib);
	while (fgets(line, sizeof(line), stats)) {
		if (line[0] == 'A')
			break;
		sscanf(line, "resident_pages %lu", &pages);
		fputs(line, stdout);
	}
	putchar('\n');
	fclose(stats);
	return pages;
}

int main(void)
{
	const unsigned int step = 24;
	const unsigned int iterations = GROUP_MEMORY_MIB / step + 1;
	long page_size = sysconf(_SC_PAGESIZE);
	volatile unsigned char *memory;
	unsigned long initial;
	unsigned long final;
	FILE *selector = fopen(PROC_PATH, "w");

	if (!selector || fprintf(selector, "%ld\n", (long)getpid()) < 0 ||
	    fclose(selector)) {
		perror("select process in " PROC_PATH);
		return EXIT_FAILURE;
	}
	if (page_size <= 0)
		return EXIT_FAILURE;
	initial = snapshot(0);
	memory = mmap(NULL, iterations * step * MIB, PROT_READ | PROT_WRITE,
		      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (memory == MAP_FAILED) {
		perror("mmap");
		return EXIT_FAILURE;
	}
	final = initial;
	for (unsigned int i = 0; i < iterations; i++) {
		for (size_t offset = i * step * MIB; offset < (i + 1) * step * MIB;
		     offset += page_size)
			memory[offset] = 1;
		final = snapshot((i + 1) * step);
	}
	munmap((void *)memory, iterations * step * MIB);
	if (final <= initial || final * (unsigned long)page_size <= GROUP_MEMORY_MIB * MIB) {
		fputs("Resident memory did not rise above the threshold\n", stderr);
		return EXIT_FAILURE;
	}
	puts("RSS increased and exceeded the configured threshold");
	return EXIT_SUCCESS;
}
