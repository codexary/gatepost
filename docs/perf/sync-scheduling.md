English | [简体中文](sync-scheduling.zh-CN.md)

# Scan latency during ticket sync

A one-CPU Docker Desktop Linux aarch64 container ran the release build with
200,000 synthetic tickets in reverse order. The gate scanned the first 5,000
barcodes and received SIGHUP at scan 500. Rebuilding validates and sorts the
list, rejects duplicate barcodes, and atomically writes the sorted file. The
parent checks the sorted result in one pass and skips sorting it again. The two
modes used the same input and ran once each, sequentially.

Kernel: `7.0.14-linuxkit`; machine: Apple silicon host, Docker Desktop Linux
aarch64. The container reported `cpu.max=100000 100000` and `cpu.weight=21`.
The latter is the container's weight relative to competing cgroups, not an
intra-container scheduling setting. The live child process reported
`child_nice=10` through `/proc/229/stat` during the background run.

| Mode | n | p50 µs | p95 µs | p99 µs | max µs |
| --- | ---: | ---: | ---: | ---: | ---: |
| Inline | 5000 | 34.2 | 43.2 | 58.0 | 47200.4 |
| Background | 5000 | 34.7 | 43.5 | 54.0 | 36387.8 |

The background run had a lower worst observed pause, 36.4 ms versus 47.2 ms.
The parent still paused to parse and install the sorted list. One run per mode
does not establish a repeatable latency benefit. Rerun it with
`sh scripts/sync-latency.sh`.

After both runs, `cpu.stat` reported `nr_periods=24`, `nr_throttled=15`, and
`throttled_usec=8064819`. These are cumulative for the container and cannot
identify which scan was throttled. A real-time sync policy such as `SCHED_FIFO`
was not measured; it could preempt scans for long enough to hurt the deadline.
