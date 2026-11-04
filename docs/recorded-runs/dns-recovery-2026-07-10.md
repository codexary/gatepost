# Data-centre DNS recovery, 2026-07-10

- Run by: Noah Williams
- Commit: `8d268d122c33ad8d29a8d143378194fe05d30121` (`fix(hub): tell a never-resolved data-centre name from an expired one`)
- Commands, from the repository root: three times `docker compose -f lab/compose.yaml stop dns`, then 12 seconds later `docker compose -f lab/compose.yaml start dns`; afterwards `docker compose -f lab/compose.yaml logs --no-log-prefix hub | grep 'event=dc_'`
- Output: the hub's `dc_` log lines over the three resolver stops.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
level=ERROR event=dc_dns state=failed reason=never_resolved
level=INFO event=dc_dns state=resolved count=1 ttl_s=5
level=INFO event=dc_link state=connected address=10.77.30.10
level=WARN event=dc_dns state=stale grace_s=30
level=INFO event=dc_dns state=recovered count=1 ttl_s=5
level=WARN event=dc_dns state=stale grace_s=30
level=INFO event=dc_dns state=recovered count=1 ttl_s=5
level=WARN event=dc_dns state=stale grace_s=30
level=INFO event=dc_dns state=recovered count=1 ttl_s=5
```
