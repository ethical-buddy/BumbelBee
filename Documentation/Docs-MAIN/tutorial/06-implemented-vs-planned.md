# 06. What Works and What Is Still Planned

This chapter is a reality check for the rest of the tutorial. A command or subsystem can be useful without being a complete operating-system feature.

## Working paths you can run

- BIOS Stage 1 and Stage 2 boot into 64-bit long mode, with E820 memory handoff.
- VGA and serial consoles, including the color boot-phase board.
- IDT, PIC, PIT, keyboard, and mouse paths.
- A simple physical page allocator and a small kernel-task scheduler.
- VFS access to `/trace`, `/bin`, `/net`, and `/proc`.
- ATA PIO and a specialized disk-backed trace filesystem.
- Selected trace sessions, built-in workload replay, first-divergence reports, and serial export for the HTML viewer.
- A `/net` loopback packet model with deterministic packet-drop experiments.
- Performance, balanced, and saver batching policies with the live `power bench` command.
- A disk-backed ELF and ring3 transition demo through `run /bin/ring3demo`.
- Two QEMU guests that discover each other, calculate a distributed prime count, and copy small objects into peer RAM.

These paths are useful for teaching and demonstration. Their scope is narrow and is described in the main docs.

## Groundwork that should not be oversold

- The syscall-shaped interface exists, but BB does not implement full POSIX semantics.
- The scheduler manages kernel tasks; it is not a complete Unix process scheduler.
- The ring3 demo has an isolated user-mapped window, not general address spaces for every process.
- APIC/SMP discovery code exists, but only the bootstrap processor is online.
- Replay works for selected profiles; it does not capture and inject every external input.
- The QEMU mesh has one built-in job and volatile RAM objects; it is not shared memory or persistent distributed storage.

## What a general-purpose OS would still need

- general per-process page tables and process creation semantics
- complete ELF loading, argument/environment setup, and user-space runtime
- robust scheduler and task lifecycle behavior across workloads
- filesystem permissions, a broader block filesystem, and a userland
- fuller device input capture and replay injection
- AP startup and multi-core scheduling
- mesh retries, failure recovery, security, and persistent replicas

## Why the distinction matters

Kernel work is often described as if a demo command proves a whole subsystem. It does not. `run /bin/ring3demo` proves that this ELF can enter ring 3 and return; it does not prove `execve` is complete. A two-guest prime job proves that this job format crosses the local QEMU link; it does not prove arbitrary process migration.

For a first hands-on session, boot BB and try `help`, `meminfo`, `power bench 128`, then follow [Cluster Lab](../CLUSTER_LAB.md). For replay and traces, use [Replay Lab](../REPLAY_LAB.md).
