# BumbelBee Command Manual

This is the command reference for the `BB>` shell. Commands run inside the guest, unless the example says **host terminal**. Build targets such as `make cluster-node1` belong in a host terminal; they are not BB shell commands.

Start with `help` if you only need the list. Use `man <topic>` for the shorter manual built into the kernel. This file explains what each command does, when to use it, and what the output means.

## Start BB

Build from the BumbelBee repository on a Linux host:

```sh
make all
```

Boot a terminal-only guest:

```sh
make run
```

Boot the VGA window:

```sh
make run-window
```

For two networked guests, use two host terminals and start one command in each:

```sh
# Host terminal 1
make cluster-node1
```

```sh
# Host terminal 2
make cluster-node2
```

Once a guest has booted, the rest of the commands in this guide go at its `BB>` prompt.

## Shell and help

### `help`

Prints the commands currently registered in the shell.

### `man <topic>`

Prints a short manual page from inside the kernel. Try `man commands`, `man ping`, `man power`, or `man cluster`.

### `clear`

Clears the VGA console view. It does not erase trace sessions on disk.

### `gui on` and `gui off`

Turns the colored console dashboard on or off. The dashboard shows live kernel counters around the shell output; it does not change the kernel’s scheduling or tracing behavior.

## Files and the VFS

BB exposes files under `/trace`, `/bin`, `/net`, and `/proc`. Some paths are persistent disk files; others are live kernel views or simulated network endpoints.

### `ls [path]`

Lists the root layout or supported directory-like paths. Useful examples:

```text
ls
ls /bin
ls /net
ls /trace
```

### `cat <path>`

Reads a file or live status view and prints it. For example:

```text
cat /proc/tasks
cat /proc/aspace
cat /net/stats
cat /net/rx/queue
cat /trace/index
```

### `write <path> <data>`

Writes text to a VFS path. For example, this sends a loopback packet through NetFS:

```text
write /net/tx hello-from-bb
```

Other useful writable paths include `/net/rx/inject` and `/net/config/loopback`.

### `open <path> <r|w|rw>`

Opens a path through the file-descriptor interface. The shell prints the descriptor number. Example:

```text
open /net/stats r
```

### `readfd <fd>`, `writefd <fd> <data>`, and `close <fd>`

Operate on a descriptor returned by `open`. For a quick read example:

```text
open /net/stats r
readfd 0
close 0
```

Use the descriptor number BB printed if it is not `0`.

## Programs and tasks

### `run <path> [args]`

Runs one of BB’s stable shell-facing program paths. Examples:

```text
run /bin/ping loopback 1
run /bin/netstat
run /bin/ring3demo
```

`/bin/ring3demo` is the clearest user-mode demonstration: it loads a disk-backed ELF image, enters ring 3, performs its syscall path, and returns to the shell. Some `/bin` programs still route through shell helpers; this is not yet a general process loader.

### `fork`

Creates a child kernel task using the syscall-shaped kernel interface. Use `proc` afterward to inspect task state.

### `execve <path> [arg]`

Exercises the current exec interface. It is still a development path, not a complete POSIX `execve` implementation. For the stable ELF demonstration, use `run /bin/ring3demo`.

### `waitpid <pid>`

Waits for the named task to reach its zombie state. The scheduler and process model are small kernel prototypes, not a full Unix process environment.

### `ps` and `proc`

`ps` prints a compact task view. `proc` prints more task details, including state, ticks, yields, and lifecycle times.

### `ping <target> [count]`

Sends ICMP-like probes through the `/net` loopback model and prints sent, received, and loss counts. Example:

```text
ping loopback 3
```

This is not an Internet ping command.

### `netstat`

Prints NetFS packet counters and the current loopback state. It describes the in-kernel `/net` experiment, not the VirtIO mesh link.

### Workload commands: `attack_sim`, `sysload`, `lifecycle_test`

These start small kernel workloads for scheduler and trace experiments:

- `attack_sim` emits a synthetic exploit-like event sequence.
- `sysload` starts several workers to make scheduling activity visible.
- `lifecycle_test` starts short-lived tasks so their state changes can be inspected with `proc`.

They are controlled teaching workloads, not security exploits or general-purpose load generators.

## `/net`: packet files, loopback, and fault injection

The `/net` tree is an in-kernel packet loopback experiment. It is separate from the real Ethernet frames used by the two-guest cluster.

### `net send <payload>`

Shortcut for writing the payload to `/net/tx`.

### `net inject <payload>`

Places a payload into the receive side through `/net/rx/inject`.

### `net loopback <0|1>`

Enables or disables reflection of transmitted loopback packets.

### `net fault status`

Shows the active fault policy and the number of injected drops.

### `net fault drop-every <n>`

Drops every nth packet in the simulated loopback path. The accepted range is 1 through 32. For example, `net fault drop-every 3` drops every third packet.

### `net fault clear`

Turns off the injected drop policy.

### `sim [count]`

Writes a burst of small packets using the current power mode, lets queued work flush, and prints packet and wakeup counters. Use `sim 8` for a short live example.

## Power policy and the live benchmark

The power subsystem batches keyboard delivery and `/net` transmit work. Its counters describe software wakeups and flushes; they do not measure actual energy use.

### `power status`

Shows the active mode and accumulated wakeup, coalescing, keyboard flush, and network flush counters.

### `power perf`, `power balanced`, and `power saver`

Choose an immediate, mixed, or more aggressively batched policy. `balanced` is the default. `saver` is useful when you want the batching difference to be obvious.

### `power bench [writes]`

Runs the same number of freshly generated `/net/tx` payloads under all three policies and prints TX/RX, drops, service activations, flush batches, average batch size, PIT ticks, TSC cycles per write, and a checksum. The default is 256 writes; the accepted range is 1–1024.

For a clean comparison, try:

```text
power bench 128
```

Then try a different condition:

```text
net fault drop-every 3
power bench 120
net fault clear
```

The faulted run should show 40 injected drops and 80 received packets for each policy. Guest timing varies with QEMU and host load; packet counts and software batching counters are the useful comparisons.

## Cluster: two QEMU guests

The mesh needs the two host-side targets running. In each guest, `cluster status` should show one peer online before you dispatch work.

### `cluster status`, `cluster peers`, and `cluster nodes`

All three show the local node and discovered peers. The output includes MAC-derived node IDs, online/stale state, advertised free RAM and CPU count, heartbeat TX/RX counts, peer age, and timeout. The resource values are advertisements; a guest cannot directly read another guest’s memory.

### `cluster id <1..255>`

Changes the local protocol node ID until reboot. The QEMU targets already use distinct MAC-derived IDs, so this command is mainly for experiments. Never give both active guests the same ID.

### `cluster run primes <limit>`

Splits a prime-counting interval between the local kernel and online peers, then combines the returned counts. The supported limit is 3–100000. Try:

```text
cluster run primes 1000
```

With both target guests online, the expected result is 168 with two contributors. The remote kernel computes a range; the coordinator owns the request and final sum.

### `cluster put <key> <value>`

Stores a small key/value object in the local bounded RAM table and asks online peers to copy it. Keys are at most 15 characters and values at most 47 characters. Example:

```text
cluster put showcase distributed-ram
```

Look for a replica acknowledgement on the source and a replication message on the peer.

### `cluster get <key>`

Returns a local copy if present; otherwise asks online peers and caches a received value. To see a true remote fetch, store the key on node 1 before node 2 starts, then run `cluster get <key>` on node 2. If both are already online and you used `cluster put`, the receiving node has a local copy, so `get` will correctly report `source=local-ram` instead.

### `cluster objects`

Lists the local in-memory object cache. This is volatile RAM storage, not a shared address space, disk replication, or a distributed filesystem.

## Trace, replay, and the viewer

BB has two related ways to record work. `trace start` records events without selecting a demo profile; `demo record <profile>` records a supported replayable workload and its settings.

### `demo record <attack|sysload|lifecycle|netburst>`

Runs and records one built-in profile. For a packet fault experiment:

```text
net fault drop-every 3
demo record netburst
trace list
```

The netburst profile sends twelve loopback frames. With every-third-drop active, expect 12 transmitted, 8 received, and 4 injected drops. Use `trace list` or `cat /trace/index` to find the session ID.

### `demo replay <id>`

Reruns the profile saved with that session and compares its generated event sequence. A matching run reports a pass and matched-event count. For `netburst`, it restores the saved fault policy.

### `demo replay <id> live-faults`

Keeps the current fault policy to demonstrate where changed packet behavior first diverges. Example:

```text
net fault drop-every 2
demo replay 1 live-faults
```

Replace `1` with the session ID from `trace list`. Replay is implemented for selected workloads, not arbitrary programs or complete machine state.

### `trace start` and `trace stop`

Start and stop a general trace session. Stopping computes session metadata and writes it to the trace filesystem.

### `trace list`, `trace stats`, `traceview <id>`, and `replay session <id>`

- `trace list` prints session IDs and metadata.
- `trace stats` shows current trace volume, drops, and buffer information.
- `traceview <id>` prints a readable summary of a saved trace.
- `replay session <id>` validates a stored session through the lower-level replay interface.

### `trace export <id>`

Prints structured `BBTRACE` records on serial. Capture the output on the host and render the HTML timeline:

```sh
python3 tools/trace_viewer.py qemu-serial.log trace-session.html --session 1
```

The viewer is a host tool; run it from the repository, not at the guest prompt. See [Replay Lab](REPLAY_LAB.md) for capture details.

## System inspection

### `uname` and `uptime`

Print the kernel identity and PIT-based uptime.

### `meminfo` and `fsinfo`

Show the memory allocator’s current accounting and trace filesystem state.

### `irqstat`

Print interrupt counts by vector. It is useful for confirming that timer and input interrupts are arriving.

### `smpinfo`

Show CPU discovery and APIC/SMP state. Current builds discover CPUs but only bring the bootstrap processor online.

### `state`, `perf`, `explain <topic>`, and `posix status`

- `state` gives a quick kernel snapshot.
- `perf` prints subsystem counters.
- `explain <topic>` prints an in-kernel note about a topic such as `kernel`, `scheduler`, `trace`, `fs`, `replay`, `proc`, `smp`, `net`, or `posix`.
- `posix status` lists the compatibility pieces that exist and the ones still missing.

## Suggested order for a first visit

```text
help
meminfo
cluster status
cluster run primes 1000
cluster put demo hello
cluster objects
power bench 128
```

Then use [Cluster Lab](CLUSTER_LAB.md) for the two-window demo or [Replay Lab](REPLAY_LAB.md) for the trace and fault-injection workflow.
