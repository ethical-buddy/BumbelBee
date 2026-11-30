# Next Engineering Milestones

This list starts from the code that is in the repository now. It separates a working demonstration from the next pieces that would make the prototype more robust.

## Current baseline

- BIOS boot into an x86-64 monolithic kernel, with VGA and serial phase output.
- Shell, PIT/PIC interrupts, keyboard and mouse paths, basic memory accounting, and a small scheduler.
- VFS namespaces for `/trace`, `/bin`, `/net`, and `/proc`.
- Disk-backed trace sessions and selected-profile recording/replay.
- A generated `/net` power benchmark, deterministic loopback packet drops, and an HTML trace viewer.
- An opt-in legacy VirtIO-Net path for two QEMU guests, with peer discovery, prime counting, and volatile RAM object replication.
- A ring3 demonstration using a disk-backed ELF and an isolated user-mapped window.

These are prototype boundaries, not a claim of full POSIX behavior, arbitrary deterministic replay, production cluster reliability, or multi-core scheduling.

## Good next steps

### 1. Make the mesh resilient

Add request IDs with duplicate suppression, acknowledgements and bounded retries, peer-loss handling during a job, and clear queue/resource limits. Add a test for starting guests in either order and stopping one during work. The current mesh has no authentication or encryption; that should be addressed before connecting anything beyond local QEMU guests.

### 2. Measure the benchmark more carefully

Repeat trials, report distributions rather than one timing sample, and make the unit and source of each counter explicit. For physical energy claims, use external measurement hardware; guest TSC and wakeup counters cannot establish watts or joules.

### 3. Improve trace coverage and cost reporting

Identify missing input sources, measure recorder overhead, and add captured-event injection for a limited new workload before expanding replay claims. Keep each profile deterministic and testable while extending coverage.

### 4. Add persistence to the mesh as a separate experiment

The current object cache is volatile. A next storage milestone could write versioned objects to each guest's own ATA-backed filesystem, then test restart recovery and replica disagreement. Do not present this as a shared disk until consistency and failure cases are implemented.

### 5. Grow the process and memory model

The existing ring3 demo proves a privilege transition and return path. A full process loader, general per-process address spaces, a proper allocator, and complete lifecycle behavior are larger tasks. They should be added incrementally with tests before claiming POSIX process support.

## A sensible order

First keep the current smoke and two-QEMU integration checks passing. Then harden one mesh failure mode at a time, measure replay overhead, and only then expand the protocol or storage model. That order gives each screen-visible feature a result that can be reproduced and explained.
