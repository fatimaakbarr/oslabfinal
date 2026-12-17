# Group 10 build log

## Existing VM and source

- OSLab uses Ubuntu 24.04.5, four vCPUs, and 6 GB RAM. The VM is in `D:\VMs\OSLab` and has a powered-off `clean` snapshot.
- Claude’s handoff recorded an initial build failure due to a missing `gawk`. It then ran `sudo apt install -y gawk` and started a second build. The recovered guest contains `gawk`, `linux-7.3.9.tar.xz`, both earlier logs, `arch/x86/boot/bzImage`, and `Module.symvers`.
- VirtualBox resumed the saved session with an unresponsive black display. A graceful shutdown request did not take effect. The user approved resetting only OSLab. Ubuntu reached the sign-in screen, and the existing guest files were recovered. The `clean` snapshot was left intact.
- Direct loopback transfer timed out. The working transfer method was a temporary VirtualBox share backed by `D:\OS FINAL PROJECT\vm-tools`, mounted as `~/oslab_exchange` in Ubuntu.

## Group 10 build

1. Extracted the original files touched by the patch from the existing Linux 7.3.9 archive. Ran `python3 prepare_kernel.py` against those files to detect divergent changes and generate `group10.patch` with `diff -ruN`.
2. Allocated x86-64 syscall numbers 473–475 and set the group parameters to `7.3.9-G10-fatima`, 150 ms RR, 64 MiB RSS, and a 3 KiB device buffer.
3. Ran `make -C oslab-group10 tests`. GCC compiled all four programs with `-Wall -Wextra -Werror`.
4. Ran the stock Ubuntu scheduler benchmark, then updated the benchmark to wait for both workers before releasing them. A valid comparison uses the same synchronized test on both kernels.
5. Ran `scripts/config --set-str LOCALVERSION '' --disable LOCALVERSION_AUTO`, `make LOCALVERSION= olddefconfig`, and `make -j4 LOCALVERSION=` in the guest. The build completed on December 17, 2026. The complete command and compiler trace is in `vm-tools/build-log.txt` in the D: workspace.
6. Built `schedinfo.ko`, `memstat.ko`, and `group_dev.ko` against the custom kernel. Ran `make LOCALVERSION= INSTALL_MOD_STRIP=1 modules_install`, `make LOCALVERSION= install`, and `update-grub`. Confirmed that `/boot/vmlinuz-7.3.9-G10-fatima` and `/boot/initrd.img-7.3.9-G10-fatima` both exist. The build exported the kernel image, configuration, three modules, sources, and four compiled test programs to the D: workspace.
7. Re-ran the scheduler benchmark with its synchronized start gate on Ubuntu `7.0.0-44-generic` to establish a 100 ms baseline. Used GRUB to reboot OSLab into `7.3.9-G10-fatima` and ran the Group 10 verification script from the boot console.
8. `uname -r`, `dmesg`, and the user-space tests confirmed the boot banner, syscall values and error codes, the 150 ms scheduler interval, and the 64 MiB RSS warning. Two concurrent writes preserved both 1536-byte records. The script exited with status 0 and exported `test_log.txt`.

The archive version matches the existing guest tree. The instructor’s assigned version and the team’s module owners are still to be confirmed.
