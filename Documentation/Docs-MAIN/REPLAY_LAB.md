# Replay and Packet Fault Lab

This lab records one small network workload, replays it, and then changes the packet-loss rule to see where the event sequence first differs. It is meant to make the trace machinery visible and repeatable.

The packets here travel through BB's in-kernel `/net` loopback model. This is not traffic through the QEMU VirtIO NIC or a physical network. The two-node mesh has its own separate guide in [Cluster Lab](CLUSTER_LAB.md).

## Record a packet-loss run

At the `BB>` prompt, enter:

```text
net fault drop-every 3
net fault status
demo record netburst
netstat
trace list
```

`netburst` sends twelve distinct payloads. With every third packet dropped, expect 12 transmitted, 8 received, and 4 injected drops. `trace list` prints the saved session ID; note it for the next commands. The ID might not be `1` if this disk image already has sessions.

## Replay the same conditions

Replace `<id>` below with the number from `trace list`:

```text
demo replay <id>
```

The normal replay restores the packet fault policy saved with the profile. It should report a passing event match for this controlled workload.

## Change one condition and find the first mismatch

Now change the live fault policy and tell replay to keep it:

```text
net fault drop-every 2
demo replay <id> live-faults
```

The event streams should diverge where the packet decisions first differ. With a run recorded at every-third-drop and replayed at every-second-drop, packet 2 is the first changed decision. The report includes the matching prefix and expected/actual event details.

When finished, clear the policy:

```text
net fault clear
net fault status
```

The current fault model supports deterministic drop-every-N (1–32). Delay, duplication, corruption, congestion, and physical-network faults are outside this experiment.

## Export the trace timeline

Use the session ID from `trace list`:

```text
trace export <id>
```

The shell prints `BBTRACE` records on serial. Capture that output on the host and pass the log to the viewer:

```sh
python3 tools/trace_viewer.py qemu-serial.log trace-session.html --session <id>
```

Open the generated HTML in a browser. Events are arranged by task and type; cause arrows connect events when the kernel knows what triggered them. The viewer checks the exported event count so a truncated serial capture is easier to catch.

## What the trace does and does not say

An event includes an ID, PIT tick, task ID, type, two event-specific values, and a cause ID when one is known. This helps explain a supported experiment, but the causal graph is incomplete by design. A zero cause ID means the kernel did not record a parent relationship for that event.

Replay reruns selected built-in profiles and compares their generated events. It is not a whole-machine snapshot, and it does not capture and inject every hardware or user input needed to replay an arbitrary program.

The guest PIT ticks are not nanoseconds. Power and packet counters describe BB's software model; QEMU does not report physical energy through these commands.

## Short screen-record plan

1. Run `net fault status` to show the starting condition.
2. Set every-third-drop, record `netburst`, and show the 12/8/4 packet totals.
3. Replay the saved session and show the passing event count.
4. Switch to every-second-drop and replay with `live-faults`; pause on the first divergence.
5. Export the session and open the HTML timeline to show event lanes and cause arrows.
6. Call out that this experiment is the `/net` loopback path, separate from the VirtIO cluster.
