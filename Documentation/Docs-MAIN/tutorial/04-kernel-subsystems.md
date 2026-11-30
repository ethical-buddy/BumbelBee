# 04. Kernel Subsystems

## Overview

The kernel is not one giant feature. It is a collection of subsystems that cooperate.

The main ones in this repository are:

- console
- serial
- memory allocator
- interrupt handling
- timer
- keyboard
- scheduler
- tracing
- ATA disk I/O
- trace filesystem
- netfs
- VFS
- shell

This file explains each one in plain language.

## Console

The console subsystem writes characters to VGA text memory.

See [console.c](../../../kernel/console.c#L1).

Important ideas:

- `row` and `col` track the cursor
- `VGA` points at the screen memory
- `console_putc` writes one character
- `console_write` writes a string
- `console_printf` formats values before output

Why this matters:

Without output, kernel debugging is extremely hard.

## Serial

The serial subsystem writes to COM1.

See [serial.c](../../../kernel/serial.c#L1).

Why serial matters:

- works well in QEMU
- survives early boot better than fancy graphics
- lets you interact with the shell from the host terminal

## Memory Allocator

The memory allocator in [memory.c](../../../kernel/memory.c#L1) is a bump allocator.

That means:

- find a usable physical region
- keep a pointer to the next free page
- each `page_alloc()` returns the current page and advances the pointer

This is simple and useful for early kernels.

It is not yet:

- a full virtual memory manager
- a buddy allocator
- a slab allocator
- a page reclamation system

## IDT And Interrupt Dispatch

The IDT is built in [idt.c](../../../kernel/idt.c#L1).

The dispatcher is in [interrupts.c](../../../kernel/interrupts.c#L1).

Current important vectors:

- `32` for PIT timer
- `33` for keyboard IRQ
- `14` for page fault

This is enough to support:

- timekeeping
- keyboard input
- fault counting
- IRQ statistics

## PIT Timer

PIT means Programmable Interval Timer.

The PIT generates regular timer interrupts.

See [pit.c](../../../kernel/pit.c#L1).

Why the timer matters:

- uptime measurement
- scheduler tick accounting
- trace timestamps

## Keyboard

The keyboard driver handles PS/2 scancodes and turns them into characters.

See [keyboard.c](../../../kernel/keyboard.c#L1).

The shell uses this to read local keyboard input. Serial input also works.

## Scheduler

The scheduler in [sched.c](../../../kernel/sched.c#L1) manages lightweight kernel tasks.

Each task has:

- PID
- parent PID
- state
- stack
- saved stack pointer
- CPU tick counter
- yield count

This scheduler is still a small kernel-task scheduler, not a full POSIX process scheduler.

Still, it already supports:

- spawning tasks
- yielding
- waiting for child completion in a basic way
- tracking zombie state

## Tracing

Tracing is one of the special ideas in this OS.

See:

- [trace.h](../../../include/trace.h#L1)
- [trace.c](../../../kernel/trace.c#L1)

The tracer records events such as:

- IRQ delivery
- shell activity
- scheduler switches
- keyboard input
- faults
- workload activity
- network events

Why this is interesting:

The system is not only trying to be an OS. It is also trying to be an execution recorder.

## ATA Disk I/O

ATA PIO access lives in [ata.c](../../../kernel/ata.c#L1).

PIO means Programmed I/O:

- the CPU actively reads and writes data words through device ports
- no DMA engine is used here

This is slower than more advanced storage paths, but simple enough for a compact kernel.

## Trace Filesystem

The filesystem in [fs.c](../../../kernel/fs.c#L1) is specialized.

It is not a full Unix filesystem.

It stores:

- a superblock
- an inode table
- contiguous trace extents

This makes trace persistence simple and robust for the current goals.

## NetFS

The virtual network filesystem in [netfs.c](../../../kernel/netfs.c#L1) extends the idea that system resources should look like files.

Paths include:

- `/net/tx`
- `/net/stats`
- `/net/rx/last`
- `/net/rx/queue`
- `/net/config/loopback`

Important design idea:

- sending a packet is modeled as writing to a file
- inspecting packet state is modeled as reading a file

This is an in-kernel loopback model, not the QEMU NIC path.

## Power Policy And The Two-Guest Mesh

`power.c` batches keyboard and `/net` transmit work. `power bench [writes]` creates payloads at runtime and compares the three modes using guest counters. These numbers show software work; they do not measure physical energy.

The separate `virtio_net.c` and `cluster.c` path talks to a legacy QEMU VirtIO-Net device. Two guests can discover each other, split the built-in prime-counting job, and replicate a small object into peer RAM. The mesh uses real virtual Ethernet frames, while `/net` remains a local loopback experiment. See [Cluster Lab](../CLUSTER_LAB.md) for the exact two-terminal setup.

## VFS

The VFS layer in [vfs.c](../../../kernel/vfs.c#L1) is a unifying layer above specific namespaces.

Right now it can open and read:

- `/net/...`
- `/proc/tasks`
- `/proc/meminfo`

Why VFS matters:

Without a VFS, every subsystem invents its own custom API.

With a VFS, different resources can be opened and used through a common interface:

- `open`
- `read`
- `write`
- `close`

That is a key step toward Unix-like design.

## Shell

The shell in [shell.c](../../../kernel/shell.c#L1) is the main user interface.

It does several jobs:

- read input from keyboard or serial
- edit the line
- dispatch commands
- print results
- trigger workloads and diagnostics

The shell is important because this kernel is very interactive and self-describing.

## Runtime Descriptor Groundwork

The runtime GDT/TSS code is in [gdt.c](../../../kernel/gdt.c#L1).

What this means today:

- the kernel now owns its runtime descriptor table setup rather than relying only on bootloader state
- the TSS groundwork is there for future user-to-kernel privilege transitions

What this does not mean yet:

- a general ring3 process model does not exist
- the ELF loader only supports the small demonstration path
- the user-mapped address-space window is not a complete per-process VM system

## What To Practice Next

Open each subsystem file and answer:

1. what state does it keep
2. what initialization function sets it up
3. what public API does it expose
4. what hardware or kernel service it depends on
