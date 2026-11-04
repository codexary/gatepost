# Unsafe signal handler demonstration, 2026-03-24

- Run by: Mateo Rossi
- Commit: `b21f66a439caf7c78591a3be5b3e3d21aca9866a` (`fix(gated): wake supervisor through nonblocking self-pipe and reap all children`)
- Commands, from the repository root: `sh scripts/unsafe-signal-handler.sh`; in the build container (`./scripts/dev.sh shell`)
- Output: the output of `sh scripts/unsafe-signal-handler.sh`.

The output lines are shown as printed.
输出各行照原样列出。

```text
ACCEPT
signal 17 received
signal 17 received
29:    printf("signal %d received\n", signal_number);
```
