# Address conflict, 2026-09-22

- Run by: Noah Williams
- Commit: `26096e087d82c76e8d6d5630d83ece6548ae9a2b` (`test(lab): reproduce another device taking a gate's address`)
- Commands, from the repository root: `sh lab/address-conflict.sh`
- Output: the output of `sh lab/address-conflict.sh` (exit status 1).

The output lines are shown as printed.
输出各行照原样列出。

```text
route from hub to gate1: 10.77.10.11 dev eth0 src 10.77.10.10 (neighbour entry on hub eth0)
before: gate1 online; hub eth0 entry for 10.77.10.11 is c2:4f:4a:36:b8:97
1: hub eth0 entry for 10.77.10.11 is be:02:ae:19:81:cd after 0.3 s: ok
2: gate1 offline after 1.7 s: ok
3: gate1 logged address_conflict with laptop MAC after 5.4 s: FAIL
laptop stays on the gates segment for 30 s
while the laptop stayed: hub eth0 entry went back to gate1 0 times and back to the laptop 0 times (sampled about every 1.3 s)
at unplug: hub eth0 entry for 10.77.10.11 is be:02:ae:19:81:cd (the laptop)
laptop unplugged; no cache is flushed
4: hub eth0 entry for 10.77.10.11 back to gate1's MAC after 15.9 s: ok
5: gate1 online on its next scan after 16.0 s: ok
after: hub eth0 entry for 10.77.10.11: 10.77.10.11 lladdr c2:4f:4a:36:b8:97 REACHABLE 
result: 1 checks failed
```
