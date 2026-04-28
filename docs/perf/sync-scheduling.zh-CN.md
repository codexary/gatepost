[English](sync-scheduling.md) | 简体中文

# Ticket sync 期间的 scan latency

合成的 5,000 张 ticket list 在第 500 次 scan 后收到 SIGHUP，随后排序、重写并
重新建立 index。重新建立 index 的步骤特意消耗 CPU。安装后的 store 按 ticket
排序并使用 binary-search lookup。两次运行使用同一 release
build，Linux container 限制为一个 CPU（`cpu.max=100000 100000`）。
`--cpu-shares=128` 对应 cgroup v2 的 `cpu.weight=21`；这个 weight 作用于整个
lab container，相对于其他 container，不会在同一 container 内单独提高 scan 的
优先级。后台子进程使用 `setpriority(PRIO_PROCESS, 0, 10)`。测量环境为
Apple 芯片上的 aarch64 Docker Desktop 虚拟机，内核为 `7.0.14-linuxkit`。

| 模式 | n | p50 us | p95 us | p99 us | max us |
| --- | ---: | ---: | ---: | ---: | ---: |
| inline | 5000 | 30.0 | 55.1 | 90.0 | 56749.2 |
| background, nice 10 | 5000 | 31.2 | 65.2 | 102.9 | 5581.3 |

后台子进程把这次观察到的最长暂停从 56.7 ms 降到 5.6 ms，但 p95 和 p99
略高。安装重建后的票单仍让主进程暂停；5.6 ms 的最大值反映了这项
成本。这只是各运行一次，不代表稳定的性能优势。复现脚本是
`scripts/sync-latency.sh`。

两次运行后，容器报告 `nr_periods=8`、`nr_throttled=1` 和
`throttled_usec=11228`。这些是 cgroup 的累计值，说明发生过配额节流，
不能指出它影响了哪一次 scan。

`SCHED_FIFO` 会让可运行的 real-time sync thread 优先于普通 scan 工作运行，
直到它阻塞或主动让出 CPU。CPU-heavy sync 可能使 scan 和运维线程得不到 CPU，
与延迟目标相反。它通常还需要此 lab container 没有的提权，因此未测量。
