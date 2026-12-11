# Norden Kernel

Independent x86_64 operating-system kernel developed from scratch.

## Current milestone

The repository is being bootstrapped. The first milestone targets a freestanding x86_64 ELF kernel, Limine-based UEFI boot, serial diagnostics, and automated QEMU smoke testing through GitHub Actions.

**Version policy:** 1.0.0 is the first intended stable release. It will not be tagged until the required functionality and tests are implemented and verified. Development builds are not stable releases.

## Build

The supported build path is GitHub Actions. Push to `main` or open a pull request to run the kernel build and QEMU smoke test.

## Bootloader

Limine is used only as the boot protocol/bootloader. The Norden kernel code is maintained in this repository and does not use the Linux kernel.

## Current status

This is an early development milestone, not a completed operating system. Memory management, scheduling, system calls, filesystems, and hardware drivers are future implementation milestones.
