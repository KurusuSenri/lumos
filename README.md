# Miniature Operating System

Final Year Project. Work in progress.

## Scope and status

| Area | What it covers | Status |
|---|---|---|
| Boot and console | Boot on QEMU virt, PL011 serial output | Done |
| Exceptions | Vector table, register save and restore, fault reporting | Done |
| Interrupts | GICv2, timer tick, UART receive | In Progress |
| Virtual memory | Static page tables, identity mapped kernel, MMU enabled | In Progress |
| Physical memory | Page allocator, page reclamation | Done |
| User mode | EL0 entry, per-task page tables, `svc` system calls | Planned |
| Tasks | Create, schedule, exit, wait, reclaim | In Progress |
| Isolation | Kernel and user memory protection, fault termination | Planned |
| Console I/O | Buffered input, blocking read, wakeup | Planned |
| Shell | User space shell and a small set of test programs | Planned |

Out of scope: persistent file system and POSIX compatibility.

## Notes

Write ups for the milestones of this implementation, mostly covering what was not obvious at first.

| Milestone | Note |
|---|---|
| Virtual memory | [AArch64 虚拟内存速成](https://senri.run/p/aarch64-va/) |

## Building and running

Requires LLVM, make and QEMU.

```
make        # build kernel.elf
make run    # run on QEMU virt: Cortex-A57, 512 MB, single core, GICv2
```

## Repository layout

```
boot.S              entry point: mask interrupts, select SP_EL1, set up the stack, clear BSS, call kernel_main
debug.c             debugging: translation check, fault test, allocator test, etc.
Vectors.S           exception vector table and register save/restore
exception.c         exception dispatch: IRQ routing and fault reporting
kernel.c            initialisation order
task.c              task management
linker.ld           memory layout, image based at 0x4010_0000, kernel_start/kernel_end bounds

drivers/uart/       PL011 serial console, polling output and receive interrupts
drivers/gic/        GICv2 distributor and CPU interface
drivers/timer/      ARM generic timer as a 100 Hz tick

mm/mmu.c            translation tables and MMU setup
mm/page_alloc.c     simple page allocator, LIFO free list, zeroed pages
```
