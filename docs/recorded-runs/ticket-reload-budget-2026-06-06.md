# Ticket reload under a 128 MiB limit, 2026-06-06

- Run by: Noah Williams
- Commit: `37e7c4826c114b213fb3279db3648c2c88ee3c59` (`docs(perf): record constrained stadium reload and paging`)
- Commands, from the repository root: `docker run --rm --memory=128m -v "$PWD:/src" -w /src gatepost-build:current python3 scripts/mapped-reload-128m.py build/release/gated`; after `./scripts/dev.sh build release`
- Output: the output of `scripts/mapped-reload-128m.py` (first of three runs).

The output lines are shown as printed.
输出各行照原样列出。

```text
kernel=7.0.14-linuxkit machine=aarch64
memory.max=134217728
memory.current.before=83628032
memory.current.after=78426112
memory.peak=134217728
faults.before.minor=1112 major=8
faults.after.minor=5482 major=17
reload=complete admitted=preserved oom_kill=0 exit=0
```
