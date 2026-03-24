[English](0002-reader-supervision.md) | 简体中文

# ADR 0002：由父进程保存票单并监管 scanner reader

- 状态：已接受
- 日期：2026-03-19
- 背景：Gatepost 闸机 reader 监管
- 决策人：Ingrid Larsen、Mateo Rossi、Noah Williams

## 背景

scanner-reader 可能退出，闸机仍须验票。reader 重启时，票的已使用标记不能消失。reader 从扫描器取得以换行结束的输入；父进程拥有 `gate_store`，包括已使用标记，并作出 `ACCEPT` 或 `REJECT` 决定。

团队比较过两种恢复范围：让 systemd 每次重启整个 `gated`，实现简单，但会丢失内存中的已用标记；让父进程单独重启 reader，可以保留标记，但父进程须维护 pipe、信号和子进程状态。两种监管作用于不同故障，决定同时采用。

## 决定

把 reader 作为 `gated` 的子进程运行。先建 pipe，再 `fork`，把子进程标准输出接到 pipe，然后用 `--reader` 参数 `exec` 同一文件。每条完整输入用两个长度字节和条码字节发送。父进程只验证完整记录。reader 失败后最多重启两次，先等 100 ms，再等 200 ms。父进程通过标记与非阻塞 self-pipe 接收 SIGTERM、SIGHUP、SIGCHLD，在普通循环里重载并用 `waitpid(-1, ..., WNOHANG)` 回收子进程。

reader 也通过自己的 self-pipe 同时等待扫描器输入与停机信号。信号即使落在停止检查之后、下一次等待扫描器之前，reader 也会立即结束这次等待，不必等满 100 ms 的 poll 超时。父进程用带 `O_CLOEXEC` 的状态 pipe 确认 reader `exec` 成功；失败时子进程写 `errno`，成功时写端自动关闭。确认后才向 systemd 发 `READY=1`。这里确认读取进程已启动且 `exec` 成功，不保证硬件已连接，也不保证已读到扫描。

外层由 systemd unit 管理整个 daemon。`Restart=on-failure`、启动限制和 watchdog 作用于整个 daemon。`Type=notify` 需要编入 `libsystemd` 的构建。

由父进程保留票单和已使用状态，只重启 reader；由 systemd 负责整个 daemon 的失败重启。

## 后果

更换 reader 时，内存中的票单状态保留。整个 daemon 重启时，内存状态不会保留。父进程要负责 pipe 分帧、子进程回收和有界重启。实验室没有在真正以 systemd 为 PID 1 的环境运行该 unit；仍须在设备上验证它的运行效果。

## 证据

Linux 集成测试检查重复拒绝、SIGHUP 重载、已用状态保留、reader 被 SIGKILL 后重启、有半行输入时的 SIGTERM、空闲 reader 收到 SIGTERM 后及时退出，以及 reader `exec` 失败时不发送 `READY=1`。把 reader 停在停止检查与等待扫描器之间再发 SIGTERM，加入 reader 的 self-pipe 之前要 102.2–113.0 ms 才退出，加入之后为 7.1–22.9 ms；标准输入、终端、已连上和连不上的模拟器四种扫描端都测过。在 Linux 7.0.14、aarch64 上，`./scripts/dev.sh test debug` 的四项测试全部通过：tickets、device、logging、supervisor。不安全 handler 的演示执行了 `printf`，没有演示死锁。

## 代码记录

[监管初版](https://github.com/codexary/gatepost/blob/aa59fcebfce213f33bfc0034752f386b8e52b269/gated/main.c)中的信号处理函数调用 `printf`；[修复提交](https://github.com/codexary/gatepost/blob/b21f66a439caf7c78591a3be5b3e3d21aca9866a/gated/main.c)改用自唤醒管道。[就绪确认修复](https://github.com/codexary/gatepost/blob/c140d33f51fa7722788f93646fe7db8a5c1b71b0/gated/main.c)增加了执行状态管道。完整实现见[监管程序改动完成后的代码](https://github.com/codexary/gatepost/tree/478c07f901f29d96537621eb4e16c040f1687867)。
