[English](gate3-crash.md) | 简体中文

# Gate 3 崩溃

崩溃来自加入合成票单和扫描进程的那次提交；回归测试和修复分别提交。未知条码使 `gate_store_find` 返回 `NULL`，随后 `gate_store_use` 读取 `ticket->used`。

在容器中检出那次提交，编译 `gcc -std=c17 -g -O0 -Ilibgate libgate/tickets.c gated/main.c -o build/debug/gated`，然后运行 `scripts/gate3-crash.sh`。脚本请求无限制 core 大小。如果宿主机的 `core_pattern` 把 core 转移到容器外，GDB 的 `generate-core-file` 会保存 `build/gate3-crash/core.gdb`。

检查命令：

```sh
gdb build/debug/gated build/gate3-crash/core.gdb
(gdb) bt
(gdb) frame 0
(gdb) info locals
(gdb) print ticket
```

Linux 运行的退出状态为 139。GDB 读取 `build/gate3-crash/core.gdb`，输出：

## Linux core 的实际输出

```text
#0  0x0000aaaaaaaa0ec0 in gate_store_use (store=0xfffffffffba8, 
    barcode=0xfffffffffaa8 "GP-GATE3-UNKNOWN") at libgate/tickets.c:50
#1  0x0000aaaaaaaa0f9c in main (argc=2, argv=0xfffffffffd38)
    at gated/main.c:11
#0  0x0000aaaaaaaa0ec0 in gate_store_use (store=0xfffffffffba8, 
    barcode=0xfffffffffaa8 "GP-GATE3-UNKNOWN") at libgate/tickets.c:50
50	    if (ticket->used) return false; /* Assumes a ticket was found: an unknown barcode has none. */
ticket = 0x0
$1 = (gate_ticket *) 0x0
```
