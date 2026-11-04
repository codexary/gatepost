# Offline reports, 2026-09-02

- Run by: Noah Williams
- Commit: `c6d1d8d5b2f6d4c6a55ab89a13a904b217c32018` (`docs(lab): record durable offline and UDP measurements`)
- Commands, from the repository root: `sh lab/offline-reports.sh`, then `docker compose -f lab/compose.yaml exec gate1 cat /var/lib/gatepost/offline.log`, then `docker compose -f lab/compose.yaml exec gate2 cat /var/lib/gatepost/offline.log`, then `docker compose -f lab/compose.yaml exec hub cat /var/lib/gatepost/reports.log`, then `docker compose -f lab/compose.yaml logs --no-log-prefix gate1 | grep -E 'event=(hub_link|offline)'`
- Environment: Docker Desktop on an Apple silicon host
- Output: the output of `sh lab/offline-reports.sh`, then gate1's offline log, gate2's offline log, the hub's reports file and gate1's hub-link log line.

The `uname` output line is left out.
省去 `uname` 输出行。

```text
 Container gatepost-venue-hub-1 Stopping 
 Container gatepost-venue-hub-1 Stopped 
ACCEPT
ACCEPT
 Container gatepost-venue-hub-1 Starting 
 Container gatepost-venue-hub-1 Started 
{"status":"ok","legacy_connections":0,"offline_duplicates":1}
2 /var/lib/gatepost/reports.log
3f9a0c561c35e755dafaa72c1a8c757a gate1 GP-000000000010
f7e7aada7c1756746c79e6201af5292f gate2 GP-000000000010
f7e7aada7c1756746c79e6201af5292f gate2 GP-000000000010
3f9a0c561c35e755dafaa72c1a8c757a gate1 GP-000000000010
level=WARN event=hub_link gate=gate1 state=offline reason=timeout
```
