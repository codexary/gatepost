# Data-centre address change, 2026-07-18

- Run by: Noah Williams
- Commit: `fa95ca7d3d0b88f97255c7882acf92f94a998e06` (`feat(hub): log the data-centre address when it changes`)
- Commands, from the repository root: `sh lab/dns-address-change.sh`, then `docker compose -f lab/compose.yaml logs --no-log-prefix hub | grep 'event=dc_'`
- Output: the output of `sh lab/dns-address-change.sh`, then the hub's `dc_` log lines.

The output lines are shown as printed.
输出各行照原样列出。

```text
10.77.30.11
hub moved to 10.77.30.11
level=INFO event=dc_dns state=resolved count=1 ttl_s=5
level=WARN event=dc_link state=failed
level=INFO event=dc_link state=connected address=10.77.30.10
level=INFO event=dc_link state=connected address=10.77.30.11 previous=10.77.30.10
```
