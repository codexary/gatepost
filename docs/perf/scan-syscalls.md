English | [简体中文](scan-syscalls.zh-CN.md)

# Scan path system calls and latency

## Gate RPCs over device TLS

Each gate RPC is one short TLS 1.3 connection with a full handshake:
gates do not resume sessions, and the hub issues no session tickets.
When the venue lab was first switched to device TLS, a connection took
about 42 ms from SYN to close. The hub sent two session tickets that no gate uses after the handshake; when the gate's `HELLO` arrived, Nagle held the hub's reply until the gate acknowledged the tickets, and that delayed ACK came about 40 ms later. After [e210b14](../../../../commit/e210b14a2a71c3d4fefaf9eaf735384f8bcd3cf6)
and [ae77947](../../../../commit/ae77947c24eab8c3a56dcaf1905b2b402a6ed36f), five consecutive link-check
connections (`HELLO` and `CONFIG`) captured on gate1's `eth0` in the
venue lab took:

| Connection | SYN to last packet (ms) |
|---|---:|
| 1 | 1.8 |
| 2 | 6.3 |
| 3 | 5.9 |
| 4 | 2.5 |
| 5 | 4.6 |

Most of each connection is the handshake, well inside the 300 ms RPC
deadline. These numbers come from the lab in Docker on an Ubuntu 24.04 aarch64
virtual machine (6 CPUs, 12 GB of memory, kernel `6.8.0-151-generic`) on one
host, not from venue hardware.

## Scan system calls

Run `./scripts/dev.sh shell`, then `scripts/scan-syscalls.sh` and `scripts/scan-latency.sh 1000` inside the container. The scripts save the full trace and output under `build/scan-observation/`. The trace filters `read,write,openat,close,clock_gettime,rt_sigaction,rt_sigprocmask,poll,ppoll,wait4`; the summary includes startup and shutdown calls, so it is not a per-scan count. The decision itself is ordinary user-space code between the last scanner `read` and the output `write`; there is no system call named “decide”.

Recorded on Docker Desktop LinuxKit `7.0.14-linuxkit` (aarch64, Apple silicon), debug build, 1000 unique synthetic scans. The load tool sends one barcode and waits for its answer before sending the next. Latency includes pipe exchange, scheduling and daemon work. Container scheduling and caches affect the values.

| Gate logging implementation | min | p50 | p90 | p95 | p99 | max |
|---|---:|---:|---:|---:|---:|---:|
| Reopen file and write each field (the first scan log, before buffering) | 125.0 µs | 148.3 µs | 387.4 µs | 506.5 µs | 840.8 µs | 4074.3 µs |
| Long-lived buffered stream | 7.6 µs | 9.8 µs | 12.7 µs | 23.1 µs | 117.1 µs | 1632.6 µs |

The one-scan trace below was recorded on the same LinuxKit kernel and aarch64 machine. It shows every wait and read of the scan line. The current single-scan trace shows the scanner's one-byte `read(0, ...)` calls, then `write(1, "ACCEPT\\n", 7)` for the stdout output backend. The buffered log stream is flushed at end of input: `write(3, "barcode=GP-000000000000 result=A"..., 38)` and `close(3)`. The log's `openat` happened before the scan. With a simulator output backend the gate writes `LIGHT GREEN` and `RELAY OPEN` to its TCP socket; the stdout backend deliberately preserves its `ACCEPT` line. Buffering can lose the last log records on a crash; the durable admission journal is implemented separately when offline reports are added.

```text
Linux 7.0.14-linuxkit aarch64
03:00:00.385826 openat(AT_FDCWD, "build/scan-observation/scan.log", O_WRONLY|O_CREAT|O_APPEND, 0666) = 3
03:00:00.385926 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999583})
03:00:00.385991 read(0, "G", 1)         = 1
03:00:00.386069 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999750})
03:00:00.386131 read(0, "P", 1)         = 1
03:00:00.386187 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999791})
03:00:00.386241 read(0, "-", 1)         = 1
03:00:00.386290 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999833})
03:00:00.386336 read(0, "0", 1)         = 1
03:00:00.386374 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999708})
03:00:00.386423 read(0, "0", 1)         = 1
03:00:00.386463 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999833})
03:00:00.386510 read(0, "0", 1)         = 1
03:00:00.386563 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999750})
03:00:00.386604 read(0, "0", 1)         = 1
03:00:00.386642 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999833})
03:00:00.386689 read(0, "0", 1)         = 1
03:00:00.386738 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999875})
03:00:00.386780 read(0, "0", 1)         = 1
03:00:00.386816 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999833})
03:00:00.386865 read(0, "0", 1)         = 1
03:00:00.386916 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999875})
03:00:00.386956 read(0, "0", 1)         = 1
03:00:00.387003 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999833})
03:00:00.387049 read(0, "0", 1)         = 1
03:00:00.387098 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999833})
03:00:00.387141 read(0, "0", 1)         = 1
03:00:00.387173 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999916})
03:00:00.387207 read(0, "0", 1)         = 1
03:00:00.387244 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999875})
03:00:00.387278 read(0, "0", 1)         = 1
03:00:00.387337 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999875})
03:00:00.387388 read(0, "\n", 1)        = 1
03:00:00.387470 write(1, "ACCEPT\n", 7) = 7
03:00:00.387522 ppoll([{fd=0, events=POLLIN}], 1, {tv_sec=0, tv_nsec=100000000}, NULL, 0) = 1 ([{fd=0, revents=POLLIN}], left {tv_sec=0, tv_nsec=99999833})
03:00:00.387562 read(0, "", 1)          = 0
03:00:00.387598 write(3, "barcode=GP-000000000000 result=A"..., 38) = 38
03:00:00.387647 close(3)                = 0
```
