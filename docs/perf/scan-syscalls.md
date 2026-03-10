English | [简体中文](scan-syscalls.zh-CN.md)

# Scan path system calls and latency

Run `./scripts/dev.sh shell`, then `scripts/scan-syscalls.sh` and `scripts/scan-latency.sh 1000` inside the container. The scripts save the full trace and output under `build/scan-observation/`. The trace filters `read,write,openat,close,clock_gettime,rt_sigaction,rt_sigprocmask,ppoll,wait4`; the summary includes startup and shutdown calls, so it is not a per-scan count. The decision itself is ordinary user-space code between the last scanner `read` and the output `write`; there is no system call named “decide”.

Recorded on Docker Desktop LinuxKit `7.0.14-linuxkit` (aarch64, Apple silicon), debug build, 1000 unique synthetic scans. The load tool sends one barcode and waits for its answer before sending the next. Latency includes pipe exchange, scheduling and daemon work. Container scheduling and caches affect the values.

| Gate logging implementation | min | p50 | p90 | p95 | p99 | max |
|---|---:|---:|---:|---:|---:|---:|
| Reopen file and write each field (the first scan log, before buffering) | 125.0 µs | 148.3 µs | 387.4 µs | 506.5 µs | 840.8 µs | 4074.3 µs |
| Long-lived buffered stream | 7.6 µs | 9.8 µs | 12.7 µs | 23.1 µs | 117.1 µs | 1632.6 µs |

The current single-scan trace shows the scanner's one-byte `read(0, ...)` calls, then `write(1, "ACCEPT\\n", 7)` for the stdout output backend. The buffered log stream is flushed at end of input: `write(3, "barcode=GP-000000000000 result=A"..., 38)` and `close(3)`. The log's `openat` happened before the scan. With a simulator output backend the gate writes `LIGHT GREEN` and `RELAY OPEN` to its TCP socket; the stdout backend deliberately preserves its `ACCEPT` line. Buffering can lose the last log records on a crash; the durable admission journal is implemented separately when offline reports are added.

```text
Linux 7.0.14-linuxkit aarch64
22:30:00.454614 openat(AT_FDCWD, "build/scan-observation/scan.log", O_WRONLY|O_CREAT|O_APPEND, 0666) = 3
22:30:00.454796 read(0, "G", 1)         = 1
22:30:00.456110 read(0, "\n", 1)        = 1
22:30:00.456199 write(1, "ACCEPT\n", 7) = 7
22:30:00.456347 write(3, "barcode=GP-000000000000 result=A"..., 38) = 38
22:30:00.456413 close(3)                = 0
```
