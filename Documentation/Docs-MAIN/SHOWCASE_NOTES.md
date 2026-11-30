# BumbelBee Showcase Notes

These are screen-recording notes, not a word-for-word speech. Use them to keep the demo moving from the visible parts of the OS toward the kernel ideas underneath.

## What the project is

BumbelBee (BB) is a compact x86-64 research operating system. It boots through a BIOS path, enters a monolithic 64-bit kernel, and opens a shell. The project is useful to show because the boot path, trace activity, packet model, batching policy, and two-guest experiment are all visible while they run.

Suggested personal motivation to adapt to your actual story:

- I wanted a college OS project where I could follow more than just the shell output: I wanted to see how boot, interrupts, scheduling, storage, and network experiments connect inside a kernel.
- I also wanted the project to be explainable from source, so each demo has a narrow command and a result that can be checked.
- The interesting part is how a small tracing-first kernel can host several experiments without presenting them as finished production features.

## Main points to land

- **Boot:** BIOS boot sector, Stage 2, E820 memory handoff, long-mode entry, then kernel initialization.
- **Observe:** selected IRQ, scheduler, shell, packet, fault, and workload events can be recorded.
- **Replay:** supported built-in workloads can be rerun and compared; a changed event sequence reports its first divergence.
- **Interface idea:** the `/net` loopback experiment is exposed through file paths such as `/net/tx` and `/net/stats`.
- **Batching:** the power policies change when keyboard and packet work is flushed; the benchmark calculates counters from a fresh workload.
- **Decentralization:** two QEMU kernels discover one another, divide a bounded prime-count job, and copy a small object into peer RAM.

## Before recording

### Host requirements

- Linux host with `make`, `gcc`, binutils (`ld` and `objcopy`), `nasm`, Python 3.9 or newer, and QEMU x86-64.
- GTK-enabled QEMU for visible windows.
- Local UDP sockets on `127.0.0.1` allowed for the two-node targets.

### Build and layout

From the BumbelBee directory:

```sh
make all
```

Keep two host terminals ready for `make cluster-node1` and `make cluster-node2`. The commands with `make` are host commands. Commands like `cluster status` are typed at the guest's `BB>` prompt.

For a clean capture, close old QEMU instances before rebuilding or starting more guests. The cluster guests use snapshot views of the same image so their trace writes remain separate.

## Screen sequence

### 1. Start with the boot board

Launch the ordinary VGA guest with `make run-window`, or begin with the node targets if the recording is focused on decentralization. Let the color-coded boot phases appear. Point out the broad order: firmware and Stage 2 handoff, memory, CPU tables, interrupts, scheduler, trace/VFS/storage, shell.

The serial side prints kernel milestones such as `BOOT 3/9` through `BOOT 9/9 READY`. The BIOS and Stage 2 work begins before C console output, so the kernel screen summarizes those earlier steps rather than showing every BIOS instruction.

At `BB>`, useful quick context commands are:

```text
help
uname
meminfo
proc
smpinfo
```

Use `smpinfo` to explain that CPU discovery groundwork is present, while only the bootstrap processor is online.

### 2. Show the file-style network interface

Type:

```text
write /net/tx hello-from-bb
cat /net/rx/queue
cat /net/stats
```

Explain that this is an in-kernel loopback model presented through VFS files. This is separate from the real virtual Ethernet frames used in the cluster portion.

### 3. Show a trace that can explain a changed run

Use the deterministic loopback fault experiment:

```text
net fault drop-every 3
demo record netburst
netstat
trace list
```

`netburst` sends twelve frames. With every third frame dropped, the useful expected packet totals are 12 sent, 8 received, and 4 injected drops. Read the session ID from `trace list`; do not assume it is `1` if the disk already has saved sessions.

Replay with the recorded condition, then change the rule:

```text
demo replay <id>
net fault drop-every 2
demo replay <id> live-faults
net fault clear
```

The first replay should match. The live-fault replay should identify the first event where the new drop pattern changes behavior. This is replay of a controlled profile, not full-machine replay.

If time permits, export a trace:

```text
trace export <id>
```

Capture the serial records on the host and render them with:

```sh
python3 tools/trace_viewer.py qemu-serial.log trace-session.html --session <id>
```

Open the HTML and point out task lanes and cause arrows. Arrows appear where the kernel recorded a parent cause; the trace is not a complete causal graph.

### 4. Show the live batching benchmark

At the guest prompt, run:

```text
power bench 128
```

The command generates payload data at runtime and runs the same count under performance, balanced, and saver. In a clean run, service activation counts are typically 128, 32, and 8, with batches of 1, 4, and 16. Packet counts should reflect the generated writes. TSC cycles and PIT ticks vary with QEMU and host load.

For a second condition:

```text
net fault drop-every 3
power bench 120
net fault clear
```

With 120 writes, expect 40 injected drops and 80 received frames per policy. This demonstrates that output is calculated for the selected workload and current fault condition. Explain clearly: these are guest software counters, not joules or watts.

### 5. Show two kernels discovering one another

Open two host terminals and run:

```sh
# Host terminal 1
make cluster-node1
```

```sh
# Host terminal 2
make cluster-node2
```

Wait until both guests reach `BB>`. Run `cluster status` in each. Node 1 should list node 2 as `ONLINE`; node 2 should list node 1 as `ONLINE`. Heartbeat `rx` should increase. `age_ticks` should remain below the configured 1200-tick timeout.

The MAC address gives each target its default node ID. The host's UDP endpoints carry Ethernet frames between the guests; inside BB, the mesh uses a custom EtherType protocol rather than guest IPv4/TCP.

### 6. Send computation to the other guest

In node 1, type:

```text
cluster run primes 1000
```

Keep node 2 visible. It should print the job range it received and the result it computed. Node 1 should report:

```text
COMPLETE prime_count_below(1000)=168 contributors=2
```

The coordinator divides `[2,1000)` into ranges, computes its part, sends a part to the peer, and sums the answers. 168 is the expected number of primes below 1000. This proves that this built-in calculation crossed the guest boundary; it does not mean arbitrary programs can migrate.

### 7. Show volatile RAM replication

With both guests online, in node 1 enter:

```text
cluster put showcase distributed-ram
```

Node 1 should report `replicas_acknowledged=1 requested=1`. Node 2 should show a replication message. Then run on node 2:

```text
cluster objects
```

Point to `showcase = distributed-ram`. This is a real copy into the peer's kernel RAM table. It is bounded and volatile; it is not persistent shared storage.

### Optional: show a remote fetch

This sequence makes `cluster get` fetch from a peer rather than read the replica produced by `cluster put`:

1. Stop both guests with `Ctrl-C`.
2. Start node 1, wait for `BB>`, then run `cluster put boot-note loaded-from-node-1` before starting node 2. It should show `requested=0`.
3. Start node 2 in the other host terminal and wait for discovery.
4. In node 2, run `cluster get boot-note`. It should report `source=peer-cache`.

Leave node 1 running during the fetch because the object exists only in volatile RAM.

## Numbers already observed

One QEMU run of `power bench 1024` with no injected faults produced:

| Policy | TX/RX | Service activations | Average batch |
| --- | ---: | ---: | ---: |
| Performance | 1024 / 1024 | 1024 | 1 |
| Balanced | 1024 / 1024 | 256 | 4 |
| Saver | 1024 / 1024 | 64 | 16 |

With `drop-every 3`, that run calculated 341 injected drops and 683 received frames per policy. These packet and batching counters are meaningful for this code path. Timing values vary and should be shown as that run's measurements, not promised constants.

The prime count for 1000 is 168. In a two-node run, show `contributors=2` and node 2's worker output as evidence that both kernels contributed.

## Source files to open if asked

- `boot/stage1.asm`, `boot/stage2.asm`: BIOS loading and transition setup.
- `kernel/kernel.c`: subsystem initialization order.
- `kernel/console.c`: boot phase board and VGA shell console.
- `kernel/trace.c`: trace storage, replay checks, divergence details, and export.
- `kernel/netfs.c`: `/net` loopback, queue, and injected-drop behavior.
- `kernel/power.c` and `kernel/shell.c`: batching policies and live benchmark.
- `kernel/virtio_net.c`: legacy VirtIO queue setup and frame I/O.
- `kernel/cluster.c`: heartbeats, prime jobs, and RAM objects.
- `scripts/test_cluster_qemu.py`: two-guest integration check.

## Claims to keep precise

- **Replay:** selected built-in profiles, not arbitrary full-system deterministic replay.
- **Network:** `/net` is simulated loopback; cluster frames use QEMU VirtIO Ethernet.
- **Power:** software counters and guest timing, not physical energy readings.
- **Decentralization:** one bounded calculation and small RAM objects; no process migration, shared memory, or persistent distributed filesystem.
- **SMP:** CPU discovery exists; multiple CPUs are not online.

The most convincing presentation shows the commands, lets the output complete, and explains exactly what the kernel counted. Avoid reading every line of source on screen; keep the source tour for questions or a short closing segment.
