# Plaintext exposure, 2026-10-19

- Run by: Noah Williams
- Commit: `bf480b6b0a6560c545f42576c1901c4f91484fff` (`test(lab): show that ticket lists and gate frames cross the venue network in the clear`)
- Commands, from the repository root: `sh lab/device-tls.sh`
- Output: the output of `sh lab/device-tls.sh` (exit status 1).

The output lines are shown as printed.
输出各行照原样列出。

```text
readiness: ok
HTTP status: 200
lines received: 100
SHA-256 equals hub list: yes
1: the staff laptop cannot read the ticket list over plaintext HTTP: FAIL
hub: scan accepted after=0s
gate id visible: yes
ticket id visible: yes
captured packets to 7000 (both directions): 24
2: a capture of the gate port does not show the gate id or the ticket id: FAIL
result: 2 checks failed
```
