# Data-centre address change, 2026-07-07

- Run by: Yuki Tanaka
- Commit: `78cd468c13952e30691c0bf04aee06b13832cb08` (`fix(hub): bound data-centre connection attempt`)
- Commands, from the repository root: the steps of `lab/dns-address-change.sh` without its restore, then `dig @10.77.20.53 api.elsworne.example +short`
- Output: The hub log lines before the change, the `dig` answer after the record moved to `.30.11`, and the hub log lines in the 20 seconds after the old server stopped.

The output lines are shown as printed.
输出各行照原样列出。

```text
dc DNS: Temporary failure in name resolution
dc resolved=10.77.30.10 cache=forever
dc connected=10.77.30.10
dc connected=10.77.30.10
$ dig @10.77.20.53 api.elsworne.example +short
10.77.30.11
dc connected=10.77.30.10
dc connect_failed=10.77.30.10 errno=115
dc connect_failed=10.77.30.10 errno=115
dc connect_failed=10.77.30.10 errno=115
dc connect_failed=10.77.30.10 errno=115
```
