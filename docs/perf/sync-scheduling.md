English | [简体中文](sync-scheduling.zh-CN.md)

# Scan latency during ticket sync

The synthetic 5,000-ticket list is sorted, rewritten and re-indexed after a
SIGHUP at scan 500 of 5,000. The re-index pass deliberately spends CPU on
the barcode bytes. The installed store keeps sorted tickets for binary-search
lookup. Both runs used the same release build in a Linux container
limited to one CPU (`cpu.max=100000 100000`). `--cpu-shares=128` produced cgroup
v2 `cpu.weight=21`; this weight applies to the whole lab container relative to
other containers, so it does not independently prioritize sync within it.
The background child used `setpriority(PRIO_PROCESS, 0, 10)`; the log confirmed
`nice=10`. Host kernel: `7.0.14-linuxkit` (arm64 Docker Desktop VM).

| mode | n | p50 us | p95 us | p99 us | max us |
| --- | ---: | ---: | ---: | ---: | ---: |
| inline | 5000 | 25.8 | 33.7 | 61.7 | 53848.8 |
| background, nice 10 | 5000 | 23.6 | 31.2 | 36.7 | 15446.6 |

The background child reduced the worst observed pause from 54 ms to 15 ms.
Its p95 and p99 were also lower in this run. Installing the rebuilt list
still pauses the parent; the 15 ms maximum shows that cost has not gone away.
These are single runs, not a claim of repeatable superiority. The script is
`scripts/sync-latency.sh`.

`SCHED_FIFO` would let a runnable real-time sync thread outrank normal scan
work until it blocks or yields. A CPU-heavy sync could starve scans and even
operational threads, contrary to the latency goal. It also normally requires
elevated privileges unavailable to this lab container, so it was not measured.
