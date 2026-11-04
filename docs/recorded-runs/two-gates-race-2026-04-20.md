# Two gates race, 2026-04-20

- Run by: Noah Williams
- Commit: `60f2c2349cdbadfb14146b2656bb1c4ec164012e` (`style(gate-hub): format admission decision logging`)
- Commands, from the repository root: `python3 scripts/two-gates-race.py HUB_BINARY GATED_BINARY defect`, then `python3 scripts/two-gates-race.py HUB_BINARY GATED_BINARY fixed`; in the build container; the first run uses `gate-hub` and `gated` built from the racy check-then-act commit (`7b0879f6`), the second the binaries of the commit above
- Output: the output of the defect run, then of the fixed run.

The output lines are shown as printed.
输出各行照原样列出。

```text
attempts=27 double_accepts=1 expected=defect
attempts=200 double_accepts=0 expected=fixed
```
