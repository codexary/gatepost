English | [简体中文](scan-syscalls.zh-CN.md)

# P2 syscall experiment

Run `./scripts/dev.sh shell`, then `scripts/scan-syscalls.sh` and `scripts/scan-latency.sh 1000` in the container. The trace script runs both `strace -f -c` and a time-stamped filtered trace. It saves the complete outputs in `build/scan-observation/`; the filtered call set is `read,write,openat,close,clock_gettime,rt_sigaction,rt_sigprocmask,wait4`. Inspect `scan.trace` from the first scanner `read(0, ...)` through `write(1, ...)` to see every call on that scan's path. The summary includes process startup and shutdown, so its totals are not per-scan counts.

The load tool sends one unique synthetic barcode, waits for its answer, then sends the next. Latency covers pipe exchange and scheduling as well as daemon processing. Both measurements used Docker Desktop LinuxKit 7.0.14, aarch64, 1000 scans, debug build, with a log file under `build/scan-observation/`. Container scheduling and storage caches affect the values.

| Version | min | p50 | p90 | p95 | p99 | max |
|---|---:|---:|---:|---:|---:|---:|
| Per-field writes, reopen per scan | 113.9 µs | 125.3 µs | 158.0 µs | 176.8 µs | 309.0 µs | 3724.1 µs |
| Buffered, long-lived file | 1.5 µs | 3.1 µs | 4.5 µs | 5.2 µs | 24.2 µs | 705.9 µs |

The baseline scan trace shows `openat`, five `write(3, ...)` calls, `close`, then `write(1, "ACCEPT\\n", 7)`. The buffered trace shows log `openat` before input, `write(1, ...)` during the scan, then one `write(3, ...)` at EOF and `close`. Buffering can lose the last log records if the process crashes; a later durable scan journal will address that risk.
