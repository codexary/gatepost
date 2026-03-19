[English](scanner-supervision.md) | 简体中文

# Scanner 监管与信号

最初的 scanner supervisor 在 SIGCHLD handler 中调用 `printf`。`printf` 可能获取 stdio 锁或分配内存，二者都不是 async-signal-safe；如果信号打断了持有相关状态的代码，可能死锁或损坏状态。`scripts/unsafe-signal-handler.sh` 编译最初的监管程序，显示 handler 确实执行。输出包含 `signal 17 received` 和 `printf` 所在源码行。这证明不安全路径被执行，并没有证明该次运行发生死锁。

修复使用非阻塞 self-pipe。signal handler 只设置 `sig_atomic_t` 标记并向 pipe 写一个字节。普通的 `poll` 循环负责重新加载票单和清理。SIGCHLD 路径持续调用 `waitpid(-1, ..., WNOHANG)`，直到没有已退出的子进程；循环保存 reader 状态，避免后续重复回收。子进程同时轮询唤醒 pipe 与扫描器 fd，因此 SIGTERM 即使落在停止检查与下一次等待扫描器之间，也会立即结束这次等待，不必等满 100 ms 的 poll 超时。父进程拥有输出和票单，reader 拥有选中的扫描器后端。reader 重启时只重连扫描器。带 close-on-exec 的 pipe 在父进程发送 systemd `READY=1` 前确认 reader 的 `exec` 成功。

运行 `./scripts/dev.sh test debug` 执行集成测试。它检查重复拒绝、SIGHUP 重新加载、已使用状态保留、reader 被 SIGKILL 后重启、空闲 reader 收到 SIGTERM 后及时退出、失败的 `exec` 不发送 `READY=1`，以及模拟扫描器重连而输出连接保持不变。reader 用一次 pipe 写入完整的长度前缀记录；父进程在关闭前处理这些记录。终止时尚未完成的扫描器输入行不会产生决定。
