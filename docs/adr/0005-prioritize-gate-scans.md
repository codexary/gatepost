English | [简体中文](0005-prioritize-gate-scans.zh-CN.md)

# ADR 0005: Run ticket sync in a lower-priority child

## Status

Accepted. Decision date: 2026-04-29.

## Context

On 2026-04-24, staff at the pilot venue noticed slower scans while gates installed a new ticket list. The `gated` parent both answers scans and rebuilds and installs lists on SIGHUP. Inline rebuilding blocks the scan loop. A reversed list of 200,000 synthetic tickets supplies real parsing, sorting, and file-writing work.

## Decision

Keep `inline` as a comparison mode. In `background`, run one sync child at a time. The child calls `setpriority(PRIO_PROCESS, 0, 10)`, reads and validates the source, writes a same-directory temporary file, and uses `rename` only after successful `fflush`, `fsync`, and `fclose`. The parent loads the file after the child exits successfully. On failure, it retains the old list. Further SIGHUPs during a build merge into one pending request; after the current child exits, the next build reads the then-current source.

The child writes a sorted list. `gate_store_load` checks order while reading and calls `qsort` only for unsorted input; it rejects duplicate barcodes in either case. Installation preserves used-ticket state. The parent clears `child_changed` before draining `waitpid` so SIGCHLD delivered during the drain remains pending.

## Alternatives considered

- Always rebuild in the parent: simple control flow, but scans wait through the entire rebuild.
- Change only cgroup `cpu.weight`: it weights the whole container against other groups, not parent against child.
- Start another child immediately on SIGHUP: two children would write the same handoff path and would not preserve historical source versions.
- `SCHED_FIFO`: a continuously runnable real-time builder could outrank normal scan work. This policy was neither enabled nor measured here.

## Consequences

In the first `quota` run, one trial per mode showed maximum scan exchanges of 38,050.1 us inline and 32,037.0 us in background. One of 6 CPU periods was throttled. A one-CPU quota permits simultaneous execution on multiple cores, so this run cannot isolate nice scheduling. In the follow-up, `--cpuset-cpus=0` pinned the container to one CPU without a quota. Five alternating trials per mode showed maxima of 36,935.6–38,399.5 us inline and 14,421.7–15,354.0 us in background, with no reported throttling. A separate observation read `child_nice=10` from `/proc`.

The parent must still load and install the list after the child exits successfully, and this step can still pause scans. However, all five single-CPU background logs above contain only `child_started`, with no `background_complete`, indicating that the parent had not installed the new list before the 5,000 scans ended. The maxima near 15 ms in these runs were therefore not caused by installation; a more likely explanation is that the nice-10 child still received some execution time on the only CPU. `tests/test_sync_pending.py` checks the second completion, `tests/test_sync_reap.py` checks that each short child is reaped and its list installed, `tests/test_sync_empty.py` checks empty reloads, and `tests/test_tickets.c` checks unsorted and duplicate input. The short-sync test does not reproduce the lost-SIGCHLD window; the flag-order fix came from review reasoning. Measurements ran in Docker on an Ubuntu 24.04 aarch64 virtual machine (6 CPUs, 12 GB of memory) on an Apple silicon host, kernel `6.8.0-151-generic`; results depend on machine and kernel and are not field measurements.
