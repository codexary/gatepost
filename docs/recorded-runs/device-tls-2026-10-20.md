# Device TLS, 2026-10-20

- Run by: Noah Williams
- Commit: `2e80f29eeaa633da5a0b3652866992fccaa279a9` (`fix(gate-hub): serve ticket lists only over TLS once device certificates are configured`)
- Commands, from the repository root: `sh lab/device-tls.sh`
- Output: the output of `sh lab/device-tls.sh`.

The output lines are shown as printed.
输出各行照原样列出。

```text
readiness: ok
plaintext HTTP status: 404
plaintext curl exit status: 0
plaintext list returned: no
TLS curl exit status: 56
TLS bytes received: 0
hub logged handshake_failed for the staff laptop (10.77.20.30): yes
1: the staff laptop cannot read the ticket list on either listener: ok
hub: scan accepted after=1s
gate id visible: no
ticket id visible: no
captured packets to 7000 (both directions): 34
2: a capture of the gate port does not show the gate id or the ticket id: ok
result: 0 checks failed
```
