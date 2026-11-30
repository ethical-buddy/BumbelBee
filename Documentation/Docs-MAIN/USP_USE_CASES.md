# What Makes BumbelBee Worth Showing

BumbelBee is a small operating-system project, so its strongest story is not a long feature checklist. It is that the kernel makes a few low-level ideas visible enough to try, inspect, and explain from the same shell.

## The main points

### 1. A trace you can replay and inspect

BB records selected events and can rerun several built-in workloads against their recorded event sequence. If behavior changes, replay reports the first mismatch. Sessions can be stored on disk and exported to an HTML timeline with task lanes and cause arrows.

That makes the project useful for explaining how a trace is formed and how a controlled workload changes. The boundary matters: replay covers selected profiles, not arbitrary software or every hardware input.

### 2. Network experiments use the file interface

The `/net` tree gives the loopback packet experiment familiar file operations. Write a payload to `/net/tx`, read `/net/rx/queue`, and inspect `/net/stats`. The shell can inject a repeatable packet-loss rule and record the result.

The separate two-node mesh uses VirtIO Ethernet. `/net` traffic does not travel over that mesh; keeping the two paths distinct makes each experiment easier to interpret.

### 3. The batching tradeoff is visible

`power perf`, `power balanced`, and `power saver` change when keyboard and `/net` work is flushed. `power bench` generates payloads at run time and compares packet and service counters under all three modes.

This is a practical way to discuss latency versus fewer software service activations. It is not an electrical power meter, and the project does not claim watts saved.

### 4. A small job actually crosses a guest boundary

Two QEMU guests can discover each other, divide the built-in prime-counting job, and copy a small object into peer RAM. That gives a screen recording a visible remote worker and a returned result.

The mesh is an early prototype: one job format, a bounded volatile object cache, and a local QEMU link. It does not migrate arbitrary processes, share memory directly, or provide persistent distributed storage.

### 5. The boot sequence is part of the demo

The colored VGA phase board and serial milestones make the BIOS-to-shell startup visible. It gives a useful starting point before opening the shell and running experiments.

## Who might use it

- Students following a boot chain, interrupt path, scheduler, VFS, or trace implementation.
- Kernel hobbyists who want a compact codebase for experimenting with system interfaces.
- Systems classes that need a live example of tracing, batching, packet faults, and a narrow distributed job.
- Presenters who want to show both implementation and the output produced by actual guest runs.

## How to describe it

**In one sentence:** BumbelBee is a small x86-64 research OS that makes tracing, file-modeled networking, batching policy, and a two-guest QEMU experiment visible from its kernel shell.

**In a paragraph:** BB boots from a BIOS image into a 64-bit monolithic kernel. It records selected kernel events and replays controlled workloads, exposes a loopback packet model through `/net`, and compares live batching counters across three policies. An optional VirtIO mesh connects two QEMU guests so they can divide a prime-counting job and replicate a small object in RAM. The prototype is deliberately narrow, and its docs distinguish measured behavior from features that are still planned.
