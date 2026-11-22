# Voder OS Development Guide

## Current Status (actual)

Voder OS is a Unix-like x86_64 kernel booted by Limine. The kernel reaches
user mode, runs `init` and a shell, loads static-PIE ELF programs, and supports
SMP, ASLR and NX/DEP.

> The previous version of this file described an early "Boot loop / triple
> fault" state. That is no longer accurate — see `README.md` and the
> `*_IMPLEMENTATION.md` notes for the current feature set.

### Implemented

1. **Boot**: Limine 7.x, BIOS + UEFI hybrid ISO, higher-half kernel
2. **Memory**: PMM with a bitmap built from the Limine memory map (any RAM
   size), page tables, user address spaces
3. **CPU**: IDT/GDT/TSS, PIC, PIT, EFER.NXE, CR0.WP, optional SMEP, SSE
4. **SMP**: код готов (per-CPU GDT/TSS/stack, LAPIC, IPI, `/proc/smp`), но
   запрос Limine по умолчанию отключён из-за нестабильного старта AP на реальном
   BIOS; включается `-DVODER_ENABLE_SMP=1`
5. **Security**: static-PIE user programs with kernel-applied RELATIVE
   relocations, randomized load bias and user stack, stack guard page, W^X
6. **Syscalls**: 21 calls including VFS, processes, framebuffer and uptime
7. **VFS**: ramfs, FAT32 (ATA PIO), procfs (`version`, `cpuinfo`, `meminfo`,
   `uptime`, `smp`, `security`)
8. **Userspace**: custom libc, shell with a large command table, `init`,
   `fractal` (C++), `gui`, `rtos_demo`

### Known limitations

- User process scheduling runs on the BSP only; APs handle timer ticks and
  IPI-dispatched kernel work. Full per-CPU runqueues are future work.
- Storage is ATA PIO only — no AHCI/NVMe/USB storage drivers yet. Booting on
  "any computer" means BIOS/UEFI boot and memory detection, not full hardware
  support.
- No ASLR for the kernel itself, no lock-free VFS, no additional hardening
  such as shadow stacks/CET.
- This is a learning OS, not a production kernel.

### Build / run

```bash
./build.sh          # make all + ISO
./run.sh            # QEMU, 256 MB, serial console
make run            # QEMU with an ATA disk image
```

Boot checks:

```bash
qemu-system-x86_64 -cdrom build/voder.iso -m 1G -smp 8 -serial stdio
cat /proc/smp; cat /proc/security; cat /proc/meminfo
```

### Code style

K&R style, 4-space indentation, comments for non-obvious logic.
