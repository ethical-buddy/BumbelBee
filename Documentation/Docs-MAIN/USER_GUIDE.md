# User and Research Guide

This guide gives the short tour of BumbelBee (BB): what boots, what can be tried from the shell, and where the prototype stops. The [Command Manual](COMMAND_MANUAL.md) has the full command reference; the [Architecture notes](ARCHITECTURE.md) explain the implementation boundaries in more detail.

## What BB is

BB is a compact 64-bit monolithic research kernel that boots through a BIOS path into an interactive shell. It is a place to explore kernel-visible behavior: interrupts, task scheduling, file interfaces, traces, packet handling, and small user-mode transitions.

The distinctive part is how these ideas meet in one project. Selected events can be recorded and replayed for built-in workloads; the packet experiment is exposed as files under `/net`; a live benchmark compares batching policies; and an optional QEMU mesh demonstrates a job and RAM object moving between two guests.

The replay, power, and `/net` numbers are useful because the kernel computes them from each run. They are software experiment results, not claims about physical energy or arbitrary application replay.

## Boot path

The machine starts in the BIOS boot sector. Stage 2 reads the E820 memory map, enables the required CPU modes, prepares page tables, loads the kernel, and transfers control to x86-64 entry code. The kernel brings up memory accounting, interrupt handling, the timer, task support, trace storage, and the shell.

The VGA console shows these phases as they happen. The serial console prints the same milestones, so the sequence can be recorded even without a graphical window.

## Kernel and hardware at a glance

The kernel is monolithic. Its current device path includes VGA text output, COM1 serial, PIT timer interrupts, the legacy PIC, PS/2 keyboard and mouse state, ATA PIO storage, and an opt-in legacy VirtIO-Net driver for the cluster targets.

The scheduler and memory allocator are intentionally small. BB has kernel tasks and user-address-space groundwork, but it is not a multi-user OS and its scheduler does not bring up additional CPUs. `smpinfo` shows what the kernel discovered and which CPUs are actually online.

## Files as the operator interface

The VFS exposes kernel state and experiments through a few paths:

- `/proc` exposes task and address-space information.
- `/trace` lists saved sessions and trace data.
- `/bin` contains the small file-backed executable images.
- `/net` exposes the loopback packet experiment through reads and writes.

For example, `write /net/tx hello` transmits a simulated loopback packet, while `cat /net/stats` shows its counters. This path is deliberately not the same as the QEMU Ethernet device used by the cluster.

## Tracing and replay

The trace recorder captures selected kernel events with IDs, PIT ticks, task IDs, event-specific values, and a cause ID where the kernel knows the relationship. Trace sessions can be stored on disk, inspected after reboot, and exported as structured records.

The built-in `attack`, `sysload`, `lifecycle`, and `netburst` profiles are controlled experiments. BB can rerun those profiles and compare the new event stream with the saved one. If a comparison changes, the replay report identifies the first mismatch. This is a practical replay lab, not complete deterministic replay of any program or all physical input.

`trace export <id>` feeds `tools/trace_viewer.py`, which creates a standalone HTML timeline. The timeline groups events by task and draws cause arrows when the trace contains a parent relationship.

## Power policy experiment

The power subsystem batches keyboard delivery and `/net` transmit work. `power perf`, `power balanced`, and `power saver` select the policy. `power bench [writes]` then generates payloads and runs comparable trials under all three modes.

The output includes TX/RX counts, drops, service activations, batches, PIT ticks, TSC cycles per write, and a checksum. Changing the write count or enabling `net fault drop-every N` changes the measured run. The counters measure work inside the guest; they do not measure watts or joules.

## Two-guest resource mesh

The optional `make cluster-node1` and `make cluster-node2` targets start two QEMU guests connected by host-local UDP endpoints. Inside the guests, legacy VirtIO-Net carries Ethernet frames with a small BumbelBee protocol.

The current mesh demonstrates three concrete actions:

1. Heartbeats discover peers and advertise a free-RAM estimate and CPU count.
2. `cluster run primes 1000` splits the calculation between the coordinator and online peers; the expected result is 168.
3. `cluster put key value` copies a bounded object into peer RAM, and `cluster get key` can fetch a missing local object from a peer.

The object cache is volatile. There is no shared address space, persistent replicated disk, arbitrary process migration, or general guest TCP/IP stack. See [Cluster Lab](CLUSTER_LAB.md) for the two-window setup and screen-record sequence.

## Suggested first session

Build and boot from a Linux host:

```sh
make all
make run-window
```

At `BB>`, try:

```text
help
meminfo
power bench 128
net fault drop-every 3
demo record netburst
trace list
```

Then start the two cluster targets in separate host terminals and follow [the cluster lab](CLUSTER_LAB.md). The manual has the exact syntax for these and the other shell commands.

## What is deliberately still small

- Replay is limited to selected built-in profiles; arbitrary hardware input is not captured and injected.
- `/net` models loopback packets. The cluster is the separate VirtIO Ethernet experiment.
- Power results are software activity counters, not physical energy readings.
- The file system focuses on trace persistence and small executable images; it is not a general Unix file system.
- The allocator is simple, and SMP groundwork does not mean multiple CPUs are online.
- The cluster has one built-in distributed job and a bounded volatile object cache. It is not a production distributed OS.

Those limits are part of the project explanation. They make it clear what the current code can demonstrate and what remains a real next step.
