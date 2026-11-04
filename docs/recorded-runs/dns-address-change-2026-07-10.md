# Data-centre address change, 2026-07-10

- Run by: Yuki Tanaka
- Commit: `8d268d122c33ad8d29a8d143378194fe05d30121` (`fix(hub): tell a never-resolved data-centre name from an expired one`)
- Commands, from the repository root: the steps of `lab/dns-address-change.sh` without its restore, then `dig @10.77.20.53 api.elsworne.example +short`
- Output: The hub log lines before the change, the `dig` answer after the record moved to `.30.11`, and the hub log lines in the 20 seconds after the old server stopped.

The output lines are shown as printed.
输出各行照原样列出。

```text
level=ERROR event=dc_dns state=failed reason=never_resolved
level=INFO event=dc_dns state=resolved count=1 ttl_s=5
level=INFO event=dc_link state=connected address=10.77.30.10
$ dig @10.77.20.53 api.elsworne.example +short
10.77.30.11
```
