# Fatima Linux · OS Lab Group 10

The x86-64 kernel base is Linux 7.3.9 from the existing Ubuntu 24.04.5 VM. The group build is `7.3.9-G10-fatima`. The boot banner includes roll numbers 242717, 242753, and 242784.

| Area | Group 10 implementation |
| --- | --- |
| System calls | 473 reads the calling task, 474 returns the group settings, and 475 reads an accessible process by PID. |
| Scheduling | `SCHED_RR` defaults to 150 ms. `/proc/schedinfo_g10` lists process leaders and their scheduling data. The `policy` module parameter filters numeric policies. |
| Memory | `/proc/memstat_g10` accepts a PID and reports RAM, address-space metrics, page faults, and virtual memory areas. The default RSS warning threshold is 64 MiB. |
| Device and I/O | `/dev/group10` is a 3 KiB FIFO byte buffer. The driver serializes access with a mutex, waits for data on a blocking read, and exposes `/proc/group10_stats`. |

## Rebuild from the patch

From a pristine Linux 7.3.9 tree, with Ubuntu kernel build dependencies installed and the Group 10 configuration available:

```sh
patch -p1 < /path/to/group10.patch
cp /path/to/.config .config
make LOCALVERSION= olddefconfig
make -j4 LOCALVERSION=
make -C oslab-group10 KDIR="$PWD" LOCALVERSION= all
sudo make LOCALVERSION= INSTALL_MOD_STRIP=1 modules_install
sudo make LOCALVERSION= install
sudo update-grub
```

Reboot and select `7.3.9-G10-fatima`. Keep the Ubuntu stock kernel in GRUB for recovery. From the kernel tree, load the three modules and run the tests:

```sh
uname -r
sudo dmesg | grep -F 'OSLab: fatima'
cd oslab-group10
./syscalltest
sudo insmod schedinfo.ko
sudo insmod memstat.ko
sudo insmod group_dev.ko
head /proc/schedinfo_g10
sudo ./schedtest
sudo ./memtest
sudo ./devtest
sudo dmesg | grep -F 'exceeds 64 MiB RSS'
cat /proc/group10_stats
sudo rmmod group_dev memstat schedinfo
```

The device and memory proc entry require root access. The scheduler benchmark pins both workers to one CPU so that they actually contend. The memory warning is emitted when statistics are read for a process above the RSS threshold. Device reads remove the returned bytes from the buffer, and the byte-count ioctl reports bytes currently buffered.

The group has yet to assign the four areas to members. Each owner should review, run, and document their area and record their own contributions in Git before the viva.
