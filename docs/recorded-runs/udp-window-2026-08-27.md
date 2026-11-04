# UDP report window, 2026-08-27

- Run by: Noah Williams
- Commit: `26f59be22734d0443cad3bd263a315fd98d79e4e` (`feat(gate): persist offline admissions and report over TCP`)
- Commands, from the repository root: `sh lab/udp-window.sh`
- Output: the output of `sh lab/udp-window.sh`.

The output lines are shown as printed.
输出各行照原样列出。

```text
Linux 6.8.0-151-generic aarch64
loss=0% window=1 delivered=100 retransmissions=0 elapsed_ms=2192 reports_per_sec=45.62
loss=0% window=8 delivered=100 retransmissions=0 elapsed_ms=308 reports_per_sec=324.68
loss=5% window=1 delivered=100 retransmissions=3 elapsed_ms=2860 reports_per_sec=34.97
loss=5% window=8 delivered=100 retransmissions=38 elapsed_ms=1335 reports_per_sec=74.91
loss=20% window=1 delivered=100 retransmissions=21 elapsed_ms=6556 reports_per_sec=15.25
loss=20% window=8 delivered=100 retransmissions=66 elapsed_ms=2165 reports_per_sec=46.19
```
