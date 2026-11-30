# Architecture Notes

This page follows the boot path into the kernel and calls out what each research feature actually does. The short version: BB is a BIOS-booted x86-64 monolithic kernel with a shell, tracing, a small VFS, and several controlled experiments.

## Boot to shell

1. **Stage 1** is the BIOS boot sector. It loads Stage 2 from the disk image.
2. **Stage 2** enables A20, reads the BIOS E820 memory map, loads the kernel, installs the early GDT, prepares page tables, enters long mode, and jumps to the kernel entry.
3. **The kernel** initializes memory accounting, console output, CPU tables, interrupts, timer and input devices, scheduler, trace storage, filesystems, and the shell.

The VGA boot board advances as the kernel reaches each milestone. Serial prints the same kernel-side phases. The BIOS and Stage 2 handoff happens before C console support is available, so the first visible kernel phase summarizes that earlier work.

## Main kernel pieces

### Interrupts and time

The kernel loads an IDT, remaps the legacy PIC, and receives PIT, keyboard, and mouse interrupts. PIT ticks drive basic accounting and the cluster heartbeat lease. The cluster polls received packets from the shell loop; it is not a preemptive network daemon.

### Tasks, memory, and user mode

The scheduler manages a small set of kernel tasks with saved stacks and lifecycle state. The memory manager uses E820 information and a simple page allocation window. Address-space code provides the isolated mapping used by the ring3 demo. This is useful systems groundwork, not a complete process VM, allocator, or POSIX runtime.

SMP and APIC information can be inspected, but only the bootstrap processor is online in the current configuration.

### VFS and disk storage

The VFS offers descriptor-style `open`, `read`, `write`, and `close` access to `/trace`, `/bin`, `/net`, and `/proc`. ATA PIO backs the small trace filesystem and seeded executable images. It is not a general-purpose disk filesystem.

## Tracing and replay

Trace events carry a sequence ID, PIT tick, task ID, event type, two event-specific values, and a parent cause ID where a relationship is known. Selected shell, IRQ, scheduler, packet, fault, and workload events can be recorded. Sessions include metadata and a sequence hash and can be persisted on disk.

`demo record` and `demo replay` operate on built-in profiles (`attack`, `sysload`, `lifecycle`, and `netburst`). Replay reruns the workload and compares event sequences, reporting the first divergence. This gives the project a concrete replay experiment, but does not capture and inject every nondeterministic input to replay arbitrary applications or a whole machine.

`trace export <id>` prints BBTRACE records. `tools/trace_viewer.py` turns a captured serial log into a standalone HTML event timeline. Cause arrows are shown only when a parent was recorded; the trace is not a complete causal graph.

## Two networking paths

These are separate on purpose:

- **NetFS (`/net`)** is an in-kernel loopback model. File reads and writes drive packets, stats, and deterministic drop-every-N faults. Replay and power-bench packet counts refer to this path.
- **The cluster mesh** is an opt-in legacy VirtIO-Net driver. Two QEMU guests exchange Ethernet frames through host-local UDP endpoints and a small versioned protocol. It supports heartbeat discovery, one distributed prime-count job, and bounded volatile key/value replication.

The mesh does not provide guest IPv4/TCP, arbitrary task migration, shared virtual memory, persistent object replication, or consensus. It is a useful two-node systems demonstration with deliberately narrow operations.

## Power experiment

The power subsystem batches keyboard delivery and `/net` transmit work under performance, balanced, and saver policies. `power bench [writes]` generates payloads for each policy and reports packet counts, drops, service activations, batch sizes, PIT ticks, guest TSC cycles, and a checksum.

The comparison is live and the payloads are generated at run time. The counters describe software work inside QEMU; they do not measure electrical energy.

## Key interfaces and source map

| Area | Main files |
| --- | --- |
| BIOS boot | `boot/stage1.asm`, `boot/stage2.asm` |
| Kernel startup and console | `kernel/kernel.c`, `kernel/console.c`, `kernel/entry64.asm` |
| Interrupts and timer | `kernel/idt.c`, `kernel/interrupts.c`, `kernel/pic.c`, `kernel/pit.c` |
| Scheduler and workloads | `kernel/sched.c`, `kernel/workload.c` |
| Trace and replay | `kernel/trace.c`, `include/trace.h` |
| VFS and trace filesystem | `kernel/vfs.c`, `kernel/fs.c`, `kernel/ata.c` |
| Loopback networking and power policy | `kernel/netfs.c`, `kernel/power.c` |
| VirtIO mesh | `kernel/virtio_net.c`, `kernel/cluster.c` |
| Shell and built-in manuals | `kernel/shell.c`, `kernel/manual.c` |
| Host tools | `scripts/test_cluster_qemu.py`, `tools/trace_viewer.py` |

For line-by-line ownership, see [File Map](FILE_MAP.md). For the command surface and exact examples, see [Command Manual](COMMAND_MANUAL.md).

## Current research questions

- What is the recording cost for the supported workload profiles?
- Which kernel events are needed to explain a changed replay sequence?
- How do batching policy and queue size change software service activity?
- How should the two-node protocol add retries, duplicate handling, and failure recovery without confusing the existing local experiments?

These are open measurements and design tasks, not results that the current prototype claims to have completed.
