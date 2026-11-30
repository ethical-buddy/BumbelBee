# Replay Roadmap

BB already records selected events and replays a handful of built-in workloads. This roadmap is about closing the gap between that useful prototype and strict replay of a process or whole system.

## What works today

- Trace sessions record selected IRQ, keyboard, scheduler, shell, workload, and packet activity.
- Sessions have IDs, ticks, event metadata, cause IDs where known, and a sequence hash; the trace filesystem can persist them.
- `demo record` and `demo replay` support `attack`, `sysload`, `lifecycle`, and `netburst` profiles.
- Replay compares generated events in order and reports the first divergence for the supported runs.
- Replay uses a virtual tick source and the scheduler follows recorded choices for supported profiles.
- `trace export` produces structured output for the host-side timeline viewer.

The syscall ABI, ring3 transition, separate user-mapped window, and ELF loader are present in limited form. They do not yet amount to a general process model or a replayable POSIX runtime. Live hardware and user inputs are not fully suppressed and injected during replay.

## What a stricter replay engine would need

A stronger claim needs the kernel to identify every source of nondeterminism, save enough information to reproduce it, and prevent live events from silently changing the run. Event sequence comparison is a useful start, but matching a sequence is not the same as replaying every possible execution.

The key measurements should be:

- trace overhead during a workload
- event and byte count per session
- replay time compared with the original run
- match rate and first-divergence location
- which inputs are recorded, injected, or still uncontrolled

## Staged work

### 1. Keep the current single-core profiles boringly reliable

Files to focus on: `kernel/trace.c`, `kernel/sched.c`, `kernel/interrupts.c`, `kernel/pit.c`, and `scripts/smoke_test.sh`.

Add repeated-run checks for each profile, and report a clear verdict and first mismatch. Decide how each live IRQ is handled during replay; do not hide the fact that current replay is profile-driven.

### 2. Record inputs that can change a run

Start with keyboard and timer-facing behavior. Store the input, tick, and the point at which it should be consumed. Add one input source at a time and a test that changes it between runs.

### 3. Expand syscall and user-mode tracing

Extend the existing syscall path to record syscall number, arguments that matter, return value, and output data when it is nondeterministic. The current `run /bin/ring3demo` path is a small proof of privilege transition and return; build on that rather than claiming general process replay.

### 4. Improve execution-point precision

Ordered events alone may not reproduce when an asynchronous event interrupted a workload. Explore a stable instruction-progress counter or another execution marker, and document hardware and QEMU dependencies before relying on it.

### 5. Broaden device replay

For each device path, decide whether replay uses recorded data, a synthetic event, or the live device. Disk reads and keyboard input are natural first candidates. Avoid mixing real device responses with a replay stream without reporting it.

### 6. Treat SMP as a separate research milestone

Only the bootstrap CPU is online today. Bringing up application processors would introduce lock ordering and cross-CPU timing into the event model. Add per-CPU trace identity, IPI handling, and deterministic synchronization experiments before calling replay multi-core.

### 7. Measure, then make stronger claims

Run profiles repeatedly, report distributions and trace cost, and preserve the exact image and command sequence. If strict replay needs control below the guest, explore QEMU instrumentation as a separate layer rather than implying that the guest already controls every device event.

## Useful current interfaces

- Trace session lifecycle: `trace_start`, `trace_stop`, `trace_list_sessions` in `kernel/trace.c`.
- Replay control and comparison: `trace_replay_begin`, `trace_replay_end`, and event comparison in `kernel/trace.c`.
- Scheduler choice: replay-aware scheduling in `kernel/sched.c`.
- PIT time: `pit_ticks()` in `kernel/pit.c`.
- User-visible experiments: `demo record`, `demo replay`, `traceview`, and `trace export` in `kernel/shell.c`.

The [Replay Lab](REPLAY_LAB.md) has the commands for the current packet-fault experiment. The [Validation Report](VALIDATION_REPORT.md) records the runs that have actually been checked.
