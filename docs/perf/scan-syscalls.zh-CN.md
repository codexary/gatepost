[English](scan-syscalls.md) | 简体中文

# P2 系统调用实验

运行 `./scripts/dev.sh shell`，然后在容器内运行 `scripts/scan-syscalls.sh` 和 `scripts/scan-latency.sh 1000`。trace 脚本同时运行 `strace -f -c` 和带时间戳的过滤 trace，并把完整输出保存在 `build/scan-observation/`。过滤集合为 `read,write,openat,close,clock_gettime,rt_sigaction,rt_sigprocmask,wait4`。在 `scan.trace` 中从扫描器的第一次 `read(0, ...)` 看到 `write(1, ...)`，即可看到单次扫描路径上的全部系统调用。summary 还包括进程启动和结束，不能把总数当作每次扫描的调用数。

负载工具发送一个唯一的合成条码，等待回答，然后发送下一个。延迟包括 pipe 往返和调度，也包括 daemon 处理。两次测量都使用 Docker Desktop LinuxKit 7.0.14、aarch64、1000 次扫描、debug 构建和 `build/scan-observation/` 下的日志。容器调度和存储缓存会影响数值。

| 版本 | min | p50 | p90 | p95 | p99 | max |
|---|---:|---:|---:|---:|---:|---:|
| 每字段一次 write，每次扫描重新打开日志 | 113.9 µs | 125.3 µs | 158.0 µs | 176.8 µs | 309.0 µs | 3724.1 µs |
| 缓冲输出，长期持有文件 | 1.5 µs | 3.1 µs | 4.5 µs | 5.2 µs | 24.2 µs | 705.9 µs |

基线 trace 显示 `openat`、五次 `write(3, ...)`、`close`，然后 `write(1, "ACCEPT\\n", 7)`。缓冲版在输入前打开日志，扫描时 `write(1, ...)`，EOF 后一次 `write(3, ...)` 并关闭。进程崩溃时缓冲区中最后的日志可能丢失；以后的持久扫描日志会解决这个风险。
