English | [简体中文](gate3-crash.zh-CN.md)

# Gate 3 crash

The crash comes from the commit that added the synthetic ticket store and scan daemon; the regression test and the fix are separate commits. An unknown barcode makes `gate_store_find` return `NULL`, then `gate_store_use` reads `ticket->used`.

In the container, check out that commit and run `./scripts/dev.sh build debug`, then `./scripts/dev.sh shell` and `scripts/gate3-crash.sh`. The script requests unlimited core size. If the host's `core_pattern` redirects cores outside the container, GDB's `generate-core-file` saves `build/gate3-crash/core.gdb` instead.

Inspect with:

```sh
gdb build/debug/gated build/gate3-crash/core.gdb
(gdb) bt
(gdb) frame 0
(gdb) info locals
(gdb) print ticket
```

Native macOS reproduction exited 139 on `GP-GATE3-UNKNOWN`; gdb core output requires the Linux container run.
