ifneq ($(KERNELRELEASE),)
obj-m := schedinfo.o memstat.o group_dev.o
else
KDIR ?= /lib/modules/$(shell uname -r)/build
CFLAGS ?= -O2 -g -Wall -Wextra -Werror
TESTS := schedtest memtest devtest syscalltest

.PHONY: all modules tests clean
all: modules tests

modules:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" modules

tests: $(TESTS)

$(TESTS): %: %.c group.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $<

devtest: group_dev_ioctl.h
syscalltest: group_syscalls.h syscall_numbers.h

clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
	$(RM) $(TESTS)
endif
