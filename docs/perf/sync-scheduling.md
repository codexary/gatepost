English | [简体中文](sync-scheduling.zh-CN.md)

# Scan latency during ticket sync

The release build scanned 5,000 barcodes from a reverse-ordered list of
200,000 synthetic tickets and received SIGHUP at scan 500. The parent checks
and installs the rebuilt list after a background sync, so that step can still
pause scans. Both measurements ran in Docker on an Ubuntu 24.04 aarch64 virtual machine
(6 CPUs, 12 GB of memory, kernel `6.8.0-151-generic`) on an Apple silicon arm64 host. `sh scripts/sync-latency.sh` prints the full
terminal output.

## First measurement: CPU quota

`sh scripts/sync-latency.sh quota` (also the default) uses `--cpus=1
--cpu-shares=128`. It ran each mode once. The container reported
`cpu.max=100000 100000`, `cpu.weight=21`, and, after the runs,
`nr_periods=6`, `nr_throttled=1`, `throttled_usec=12267`. These counters
cover the container, not individual scans. A one-CPU quota can let the parent
and child run on different CPUs at once, then throttle them. Thus this run did
not isolate the effect of the child's nice value. Its background run also
polled for the child PID inside the measured container.

| Mode | p50 µs | p95 µs | p99 µs | max µs |
| --- | ---: | ---: | ---: | ---: |
| Inline | 39.9 | 54.9 | 61.9 | 38050.1 |
| Background | 38.7 | 52.1 | 60.0 | 32037.0 |

## Pinned CPU measurement

`sh scripts/sync-latency.sh one-core` pins the container with
`--cpuset-cpus=0`, without a CPU quota or explicit CPU shares. It reported
`nproc=1`, `cpuset.cpus.effective=0`, `cpu.weight=100`, and
`cpu.max=max 100000`. Five inline/background pairs ran in alternating order.
The timed runs did not poll for a PID. `cpu.stat` reported zero periods and
zero throttling both before and after the ten runs.

| Run | Mode | p50 µs | p95 µs | p99 µs | max µs |
| ---: | --- | ---: | ---: | ---: | ---: |
| 1 | Inline | 9.5 | 10.2 | 13.8 | 38306.5 |
| 1 | Background | 9.6 | 11.2 | 16.0 | 14948.7 |
| 2 | Inline | 9.8 | 11.2 | 14.7 | 38243.7 |
| 2 | Background | 9.6 | 11.0 | 15.2 | 14887.3 |
| 3 | Inline | 9.5 | 10.2 | 14.2 | 36950.2 |
| 3 | Background | 9.6 | 11.8 | 14.7 | 15354.0 |
| 4 | Inline | 9.5 | 10.3 | 14.3 | 38399.5 |
| 4 | Background | 9.6 | 10.3 | 14.0 | 14421.7 |
| 5 | Inline | 9.4 | 10.1 | 13.8 | 36935.6 |
| 5 | Background | 9.7 | 11.5 | 16.2 | 15026.5 |

Across these five runs, inline maxima ranged from 36935.6 to 38399.5 µs;
background maxima ranged from 14421.7 to 15354.0 µs. The background maximum
was lower in each pair, but remained at least 14.4 ms. All five background
logs contain only `child_started`, with no `background_complete`, indicating
that the parent had not installed the new list before the 5,000 scans ended.
The longest pauses in these five background runs were therefore not caused
by installation; a more likely explanation is that the nice-10 child still
received some execution time on the only CPU. In a separate, unmeasured
background run, `/proc/89/stat` reported `child_nice=10`. These runs show the
observed result on this machine; they do not establish a general latency
guarantee or measure a real-time scheduling policy.
