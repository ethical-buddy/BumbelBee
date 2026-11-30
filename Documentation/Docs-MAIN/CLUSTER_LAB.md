# Two BumbelBee Guests on One Host

This lab starts two copies of BB in QEMU and lets them exchange Ethernet frames. It is the cluster feature in its current, demonstrable form: each guest discovers the other, one guest can send a bounded computation to the other, and small key/value objects can be copied into peer RAM.

The mesh is separate from the `/net` loopback filesystem. The default `make run` target has no NIC; the cluster targets add legacy VirtIO-Net devices and connect them with a pair of UDP endpoints on `127.0.0.1`. The guest kernels use a small custom EtherType protocol. They do not have a general IPv4 or TCP/IP stack.

## Start both guests

Build the image once:

```sh
make all
```

Open two host terminals in the BumbelBee directory. Keep both QEMU processes running:

```sh
# Terminal 1
make cluster-node1
```

```sh
# Terminal 2
make cluster-node2
```

The guests each have 128 MiB, a different MAC address, and a snapshot view of the disk image. The addresses at the end of the MACs give them node IDs 1 and 2. The mesh sends a heartbeat every 50 PIT ticks and marks a peer stale after 1200 ticks without a valid heartbeat.

## Check discovery

After both guests reach the `BB>` prompt, enter this in **both** windows:

```text
cluster status
```

Node 1 should list node 2 as `ONLINE`; node 2 should list node 1 as `ONLINE`. The output also includes heartbeat transmit successes/failures, valid hello receives, peer age, advertised free RAM, CPU count, and MAC address. `rx=0` before the other guest starts is normal. Once both are running, the receive count should increase and peer age should stay below the timeout.

If a guest reports a peer but then marks it stale, first check `tx_ok`, `tx_fail`, `rx`, and `age_ticks` on both sides. Rising `tx_ok` with `rx=0` points to the QEMU endpoint or host network setup. Rising `rx` means valid heartbeat frames are reaching the guest.

## Send a job to the other kernel

In node 1, run:

```text
cluster run primes 1000
```

The coordinator splits `[2, 1000)` into ranges, computes one range locally, sends another range to node 2, and combines the results. Keep the node 2 window visible. It should print that it is computing its range and then the result. Node 1 should finish with:

```text
COMPLETE prime_count_below(1000)=168 contributors=2
```

The result is the number of primes below 1000. If only one peer is online, the command runs locally instead. This implementation dispatches a built-in prime-counting job; it does not move arbitrary programs or share address spaces.

## Copy an object into peer RAM

With both guests online, in node 1 enter:

```text
cluster put showcase distributed-ram
```

Node 1 should report one replica acknowledgement. Node 2 should print that the object was replicated into its RAM. To inspect it, type in node 2:

```text
cluster objects
```

Both guests should list `showcase = distributed-ram`. Objects live in a small bounded in-memory table and disappear when their guest restarts. This is useful for showing a real write and copy over the mesh, but it is not a distributed disk or shared memory.

## Show a remote fetch

This sequence leaves the value only on node 1 until node 2 asks for it:

1. Stop both guests with `Ctrl-C`.
2. Start node 1 with `make cluster-node1` and wait for `BB>`.
3. Before starting node 2, enter this on node 1:

   ```text
   cluster put boot-note loaded-from-node-1
   ```

   It should say `requested=0`, because no peer is online yet.
4. Start node 2 in the second host terminal with `make cluster-node2`.
5. After node 2 sees node 1, enter this on node 2:

   ```text
   cluster get boot-note
   ```

   Node 2 should print `source=peer-cache`. Keep node 1 running; the object is volatile.

## Quick video sequence

1. Start node 1 and node 2, showing the colored boot phases in both windows.
2. Run `cluster status` on both and point out the reciprocal online peer IDs.
3. Run `cluster run primes 1000` on node 1 while node 2's worker output is visible.
4. Run `cluster put showcase distributed-ram` on node 1, then `cluster objects` on node 2.
5. If time allows, show the remote-fetch sequence above.
6. Explain that `/net` fault replay is a separate in-kernel loopback experiment, while the cluster uses QEMU VirtIO Ethernet frames.

## Run the integration check

From a host terminal:

```sh
make test-cluster
```

The test starts two headless QEMU guests and checks discovery, the distributed prime result, and RAM replication. The host must allow local UDP sockets on ports 4454 and 4455. Both GUI targets use GTK, but the automated test runs headless.

## Current limits

- The protocol carries heartbeat, prime task/result, object write/ack, and object get/reply messages.
- Resource advertisements are estimates from each guest; they do not grant access to another VM's memory.
- The coordinator handles one prime job at a time. Retry, duplicate suppression, authentication, encryption, and consensus are not implemented.
- Objects are volatile and bounded. There is no persistent replication, block device, or distributed filesystem.
- If a peer is stopped, the other node marks it stale after its heartbeat timeout; it does not migrate active work automatically.
