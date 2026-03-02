[English](gate3-crash.md) | 简体中文

# Gate 3 崩溃

崩溃来自加入合成票单和扫描进程的那次提交；回归测试和修复分别提交。未知条码使 `gate_store_find` 返回 `NULL`，随后 `gate_store_use` 读取 `ticket->used`。

在容器中检出那次提交，运行 `./scripts/dev.sh build debug`，然后运行 `./scripts/dev.sh shell` 和 `scripts/gate3-crash.sh`。脚本请求无限制 core 大小。如果宿主机的 `core_pattern` 把 core 转移到容器外，GDB 的 `generate-core-file` 会保存 `build/gate3-crash/core.gdb`。

检查命令：

```sh
gdb build/debug/gated build/gate3-crash/core.gdb
(gdb) bt
(gdb) frame 0
(gdb) info locals
(gdb) print ticket
```

macOS 原生复现对 `GP-GATE3-UNKNOWN` 的退出状态为 139；gdb 的 core 输出需要在 Linux 容器中取得。
