# BumbelBee

**A small x86-64 research OS for making kernel behavior visible.**

## Project walkthrough

<div align="center">
  <video src="BB-explanation-in6min.mp4" width="848" controls autoplay playsinline preload="metadata">
    Your browser does not support inline playback. <a href="BB-explanation-in6min.mp4">Open the six-minute BumbelBee walkthrough.</a>
  </video>
</div>

<p align="center"><a href="BB-explanation-in6min.mp4">Open or download the video</a> · 6 minutes · audio included</p>

The player is centered, has audio enabled, and includes browser controls for volume and full screen. Browsers may block autoplay with sound; if playback does not start automatically, press play. GitHub's README renderer may remove inline `<video>` markup, so the centered link above also opens the MP4 in GitHub's media viewer.

BumbelBee (BB) boots from a BIOS disk image into a 64-bit monolithic kernel and an interactive shell. The project is intentionally small enough to follow from the boot sector to the shell, but it has enough working subsystems to run experiments instead of only printing a boot banner.

The main idea is simple: record selected kernel events, rerun a few controlled workloads, and make it possible to see where two runs stop matching. Alongside that, BB explores networking through files, wakeup reduction through batching, and a two-guest QEMU mesh that can share a small computation and volatile RAM objects.

## What you can show

### A visible boot path

The VGA screen walks through the BIOS handoff, memory setup, CPU tables, interrupts, scheduler, trace storage, and shell. Serial output prints the same kernel milestones, which is handy for headless tests and logs.

### Traces you can inspect and replay

The kernel records selected events such as interrupts, scheduler choices, shell actions, packet events, and workload activity. The built-in `attack`, `sysload`, `lifecycle`, and `netburst` profiles can be recorded and replayed. Replay compares the new event sequence with the saved one and reports the first mismatch. This is controlled workload replay; BB does not yet replay every input to an arbitrary program or reconstruct a whole machine bit for bit.

Trace sessions are stored on the disk image. `trace export <id>` prints structured events that the host-side viewer turns into a causal timeline.

### Networking as files

The `/net` tree puts the small loopback network experiment behind familiar file operations:

```text
write /net/tx hello
cat /net/rx/queue
cat /net/stats
```

The shell also has `net send`, `net inject`, and deterministic `net fault drop-every N` commands. This `/net` path is an in-kernel loopback model. The QEMU mesh below uses a separate VirtIO Ethernet path.

### A live batching experiment

`power bench [writes]` generates a new payload set each run and measures it under performance, balanced, and saver policies. It reports packet counts, injected and queue drops, service activations, batch sizes, guest timer ticks, TSC cycles, and a checksum. These counters show software work and batching; they do not measure watts or joules.

### Two QEMU guests doing useful work together

The optional `cluster-node1` and `cluster-node2` targets connect legacy VirtIO-Net devices over a host-local UDP pair. The guests discover each other, split a built-in prime-count job between their kernels, and copy small objects into each other's volatile RAM cache.

This is a working two-node experiment, not a shared-memory machine. It does not migrate arbitrary processes or provide a disk-backed distributed filesystem. The exact setup is in [the cluster lab](Documentation/Docs-MAIN/CLUSTER_LAB.md).

## Build and boot

On a Linux host, install `make`, `gcc`, `ld`/binutils, `objcopy`, `nasm`, Python 3.9 or newer, and `qemu-system-x86_64`. A GTK-enabled QEMU build is needed for the graphical window targets.

From the repository directory:

```sh
make all
make run
```

`make run` starts a headless guest with serial output in the terminal. For a VGA window, use `make run-window`.

## Run the two-node mesh

Open two host terminals in this repository. Start one target in each terminal and leave both running:

```sh
# Terminal 1
make cluster-node1
```

```sh
# Terminal 2
make cluster-node2
```

At the `BB>` prompt in both guests, run `cluster status`. Each should show the other node as `ONLINE`. Then, in node 1:

```text
cluster run primes 1000
cluster put showcase distributed-ram
```

Watch node 2 report its prime range and the replicated object. In node 2, run `cluster objects` to inspect the copy in RAM. For a complete, copyable walkthrough, see [the command manual](Documentation/Docs-MAIN/COMMAND_MANUAL.md) and [the cluster lab](Documentation/Docs-MAIN/CLUSTER_LAB.md).

## Run the checks

```sh
make all
bash scripts/smoke_test.sh
make test-cluster
```

The smoke test boots QEMU and checks the shell and stable command paths. `make test-cluster` launches two guests and checks discovery, distributed prime counting, and RAM replication. The cluster check needs local UDP sockets on `127.0.0.1` to be allowed by the host environment.

## A few useful shell commands

| Command | What to look for |
| --- | --- |
| `help` / `man commands` | Shell command list and built-in help |
| `cluster status` | Peer identity, heartbeat counters, online state, and advertised resources |
| `cluster run primes 1000` | Distributed result of 168 primes, with two contributors when both nodes are online |
| `cluster put note hello` | Replication acknowledgement from the online peer |
| `power bench 128` | Three fresh workload trials and their batching counters |
| `net fault drop-every 3` | Repeatable loopback packet loss for the replay experiment |
| `demo record netburst` | Record the twelve-packet fault experiment |
| `demo replay <id>` | Replay using the policy saved with that trace session |
| `trace export <id>` | Export events for the causal timeline viewer |
| `run /bin/ring3demo` | Load a disk-backed ELF and enter ring 3 |
| `meminfo`, `proc`, `smpinfo` | Inspect memory, tasks, and current SMP groundwork |

Command syntax and step-by-step examples are in [Command Manual](Documentation/Docs-MAIN/COMMAND_MANUAL.md).

## What is implemented and what is still a prototype

BB currently has a BIOS boot chain, x86-64 entry, E820 memory handoff, interrupt and timer handling, a kernel scheduler, shell, VFS, a small ATA-backed trace filesystem, user-mode execution for the ring3 demo, and QEMU device support for the mesh.

Some boundaries matter when describing the project:

- Replay covers selected built-in workloads, not arbitrary whole-system execution.
- `/net` is simulated loopback traffic; the mesh uses VirtIO Ethernet frames.
- The mesh shares one built-in prime job and small volatile RAM objects. It does not share guest memory or disk blocks.
- The power benchmark measures guest software counters, not physical energy.
- SMP discovery groundwork is present, but only the bootstrap CPU is online.
- The scheduler and filesystem are small research implementations, not general POSIX replacements.

Those limits are documented so a demo can show what actually works and what would make a good next research milestone.

## Project map

- [Architecture and research objective](Documentation/Docs-MAIN/ARCHITECTURE.md)
- [Detailed command manual](Documentation/Docs-MAIN/COMMAND_MANUAL.md)
- [Screen-recording showcase notes](Documentation/Docs-MAIN/SHOWCASE_NOTES.md)
- [User and research guide](Documentation/Docs-MAIN/USER_GUIDE.md)
- [Local two-node QEMU lab](Documentation/Docs-MAIN/CLUSTER_LAB.md)
- [Replay, packet faults, and trace viewer](Documentation/Docs-MAIN/REPLAY_LAB.md)
- [Validation report](Documentation/Docs-MAIN/VALIDATION_REPORT.md)
- [Source file map](Documentation/Docs-MAIN/FILE_MAP.md)
- [USPs and use cases](Documentation/Docs-MAIN/USP_USE_CASES.md)
- [Replay roadmap](Documentation/Docs-MAIN/DETERMINISTIC_REPLAY_ROADMAP.md)
- [Next milestones](Documentation/Docs-MAIN/NEXT_MILESTONES.md)
