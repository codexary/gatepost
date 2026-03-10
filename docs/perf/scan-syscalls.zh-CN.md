[English](scan-syscalls.md) | 简体中文

# 扫描路径的系统调用与延迟

运行 `./scripts/dev.sh shell`，再在容器内运行 `scripts/scan-syscalls.sh` 和 `scripts/scan-latency.sh 1000`。脚本把完整 trace 和输出保存在 `build/scan-observation/`。trace 过滤 `read,write,openat,close,clock_gettime,rt_sigaction,rt_sigprocmask,ppoll,wait4`；summary 包括启动和关闭调用，不能当作每次扫描的调用次数。决定本身是最后一次扫描器 `read` 与输出 `write` 之间的用户态代码，没有名为“decide”的系统调用。

记录环境为 Docker Desktop LinuxKit `7.0.14-linuxkit`（aarch64，Apple silicon）、debug 构建、1000 次不同的合成扫描。负载工具每次发送一个条码，等到回答后再发送下一个。延迟包括 pipe 往返、调度和守护进程的工作。容器调度与缓存会影响数值。

| 闸机日志实现 | min | p50 | p90 | p95 | p99 | max |
|---|---:|---:|---:|---:|---:|---:|
| 每次重开文件并逐字段写入（最初的扫描日志，改用缓冲之前） | 125.0 µs | 148.3 µs | 387.4 µs | 506.5 µs | 840.8 µs | 4074.3 µs |
| 长期保持的缓冲流 | 7.6 µs | 9.8 µs | 12.7 µs | 23.1 µs | 117.1 µs | 1632.6 µs |

当前单次扫描 trace 显示扫描器逐字节的 `read(0, ...)`，然后是 stdout 输出后端的 `write(1, "ACCEPT\\n", 7)`。缓冲日志在输入结束时刷新：`write(3, "barcode=GP-000000000000 result=A"..., 38)` 与 `close(3)`。日志的 `openat` 在扫描前发生。使用模拟器输出后端时，闸机会向 TCP socket 写入 `LIGHT GREEN` 和 `RELAY OPEN`；stdout 后端保留 `ACCEPT` 行。进程崩溃时，缓冲可能丢失最后的日志；离线报告阶段会单独实现持久化入场日志。

```text
Linux 7.0.14-linuxkit aarch64
22:30:00.454614 openat(AT_FDCWD, "build/scan-observation/scan.log", O_WRONLY|O_CREAT|O_APPEND, 0666) = 3
22:30:00.454796 read(0, "G", 1)         = 1
22:30:00.456110 read(0, "\n", 1)        = 1
22:30:00.456199 write(1, "ACCEPT\n", 7) = 7
22:30:00.456347 write(3, "barcode=GP-000000000000 result=A"..., 38) = 38
22:30:00.456413 close(3)                = 0
```
