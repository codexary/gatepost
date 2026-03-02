English | [简体中文](gate3-crash.zh-CN.md)

# Gate 3 crash

The crash comes from the commit that added the synthetic ticket store and scan daemon; the regression test and the fix are separate commits. An unknown barcode makes `gate_store_find` return `NULL`, then `gate_store_use` reads `ticket->used`.

In the container, check out that commit, compile `gcc -std=c17 -g -O0 -Ilibgate libgate/tickets.c gated/main.c -o build/debug/gated`, then run `scripts/gate3-crash.sh`. The script requests unlimited core size. If the host's `core_pattern` redirects cores outside the container, GDB's `generate-core-file` saves `build/gate3-crash/core.gdb` instead.

Inspect with:

```sh
gdb build/debug/gated build/gate3-crash/core.gdb
(gdb) bt
(gdb) frame 0
(gdb) info locals
(gdb) print ticket
```

The Linux run exited 139. GDB read `build/gate3-crash/core.gdb` and reported:

## Observed Linux core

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
