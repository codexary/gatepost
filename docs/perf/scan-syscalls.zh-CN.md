[English](scan-syscalls.md) | 简体中文

# 扫描路径的系统调用与延迟

## 设备 TLS 下的闸机 RPC

闸机每次 RPC 都新开一条短的 TLS 1.3 连接，完整握手一次：闸机不复用会话，hub
也不签发会话票据。场馆实验刚切到设备 TLS 时，一条连接从 SYN 到关闭要 42 ms
左右：hub 在握手后多发了两张闸机从来不用的会话票据；闸机的 `HELLO` 到达后，hub 的回复被 Nagle 算法留住，要等闸机确认票据，而闸机的延迟 ACK 约 40 毫秒后才来。[e210b14](../../../../commit/e210b14a2a71c3d4fefaf9eaf735384f8bcd3cf6) 和
[ae77947](../../../../commit/ae77947c24eab8c3a56dcaf1905b2b402a6ed36f) 之后，在场馆实验里从 gate1
的 `eth0` 上连续抓到的五条链路检查连接（`HELLO` 加 `CONFIG`）用时如下：

| 连接 | 从 SYN 到最后一个包（ms） |
|---|---:|
| 1 | 1.8 |
| 2 | 6.3 |
| 3 | 5.9 |
| 4 | 2.5 |
| 5 | 4.6 |

每条连接的大部分时间花在握手上，离 300 ms 的 RPC 期限还很远。这些数字是在一台
主机上的实验环境里测的：Docker 跑在 Ubuntu 24.04 aarch64 虚拟机中（6 个 CPU、12 GB 内存，内核 `6.8.0-151-generic`），不是场馆现场硬件上的结果。

## 扫描的系统调用

运行 `./scripts/dev.sh shell`，再在容器内运行 `scripts/scan-syscalls.sh` 和 `scripts/scan-latency.sh 1000`。脚本把完整的系统调用记录与输出保存在 `build/scan-observation/`。记录筛选 `read,write,openat,close,clock_gettime,rt_sigaction,rt_sigprocmask,poll,ppoll,wait4`；汇总数据包括启动和关闭调用，不能当作每次扫描的调用次数。决定本身是最后一次扫描器 `read` 与输出 `write` 之间的用户态代码，没有名为“decide”的系统调用。

记录环境为 Docker Desktop LinuxKit `7.0.14-linuxkit`（aarch64，Apple silicon）、调试版本、1000 次不同的合成扫描。负载工具每次发送一个条码，等到回答后再发送下一个。延迟包括 pipe 往返、调度和守护进程的工作。容器调度与缓存会影响数值。

| 闸机日志实现 | min | p50 | p90 | p95 | p99 | max |
|---|---:|---:|---:|---:|---:|---:|
| 每次重开文件并逐字段写入（最初的扫描日志，改用缓冲之前） | 125.0 µs | 148.3 µs | 387.4 µs | 506.5 µs | 840.8 µs | 4074.3 µs |
| 长期保持的缓冲流 | 7.6 µs | 9.8 µs | 12.7 µs | 23.1 µs | 117.1 µs | 1632.6 µs |

下面的单次扫描的系统调用记录来自同一 LinuxKit 内核和 aarch64 机器，包含扫描行的每次等待与读取。当前单次扫描的系统调用记录显示扫描器逐字节的 `read(0, ...)`，然后是 stdout 输出后端的 `write(1, "ACCEPT\\n", 7)`。缓冲日志在输入结束时刷新：`write(3, "barcode=GP-000000000000 result=A"..., 38)` 与 `close(3)`。日志的 `openat` 在扫描前发生。使用模拟器输出后端时，闸机会向 TCP 套接字写入 `LIGHT GREEN` 和 `RELAY OPEN`；stdout 后端保留 `ACCEPT` 行。进程崩溃时，缓冲可能丢失最后的日志；离线报告阶段会单独实现持久化入场日志。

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
