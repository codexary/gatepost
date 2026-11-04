# Data-centre sync address, 2026-10-22

- Run by: Wang Hao
- Commit: `c5372df4f6c7f48fada9441f8f2b2de6456e7e92` (`fix(gate-hub): sync from the host the data-centre probe checks`)
- Commands, from the repository root: `for svc in hub gate1 gate2; do printf '### %s\n' "$svc"; docker compose -f lab/compose.yaml logs --no-color --no-log-prefix "$svc" | grep -aE 'event=(hub_link|ticket_fetch|tls_handshake|tls_certificate|dc_sync|dc_link|status_client) ' | sed 's/^time=[0-9]* //' | sort | uniq -c; done`, then `docker compose -f lab/compose.yaml up -d --no-deps hub`, then `docker compose -f lab/compose.yaml exec -T hub printenv GATEPOST_DC_HOST`, then the same log loop again; first with `GATEPOST_DC_HOST` unset, then with the hub restarted with `GATEPOST_DC_HOST=10.77.30.11` set through a Compose override
- Output: Log lines per service with the variable unset and the number of list requests each data-centre server logged, the restart, the variable as the hub sees it, then the log lines and request counts afterwards.

The output lines are shown as printed.
输出各行照原样列出。

```text
### hub
   1 level=INFO event=dc_link state=connected address=10.77.30.10
   1 level=INFO event=dc_sync state=available
### gate1
   1 level=INFO event=ticket_fetch state=recovered
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
### gate2
   1 level=INFO event=ticket_fetch state=recovered
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
unset: dc requests=2 dc2 requests=0
 Container gatepost-venue-hub-1 Recreate 
 Container gatepost-venue-hub-1 Recreated 
 Container gatepost-venue-hub-1 Starting 
 Container gatepost-venue-hub-1 Started 
10.77.30.11
### hub
   1 level=INFO event=dc_link state=connected address=10.77.30.11
   1 level=INFO event=dc_sync state=available
### gate1
   1 level=INFO event=ticket_fetch state=recovered
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
### gate2
   1 level=INFO event=ticket_fetch state=recovered
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
set: new dc requests=2 new dc2 requests=4
```
