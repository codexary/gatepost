# Ticket trust, 2026-10-12

- Run by: Noah Williams
- Commit: `3d4f6db7bd2b572726a47b5b5005240fd466dd2c` (`test(lab): check that gates admit only tickets the data centre issued`)
- Commands, from the repository root: `sh lab/ticket-trust.sh`
- Output: the output of `sh lab/ticket-trust.sh` (exit status 1).

The output lines are shown as printed.
输出各行照原样列出。

```text
kernel=Linux 7.0.14-linuxkit aarch64
gate1 local list SHA-256 matches hub; gated running: ok
gate2 local list SHA-256 matches hub; gated running: ok
readiness: ok
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
hub: listening=0.0.0.0:7000 mode=pool workers=8 queue=64
gate1 local list SHA-256 matches hub; gated running: ok
gate1: after=12.962s level=INFO event=ticket_reload state=complete count=102
gate1 installs the changed list: ok
gate1 scan barcode=GP-000000000000
gate1: after=13.548s level=INFO event=hub_link gate=gate1 state=online
gate1: ACCEPT
hub: after=13.548s level=INFO event=scan gate=gate1 ticket=GP-000000000000 result=ACCEPT decision_us=4
gate1 barcode=GP-000000000000 result=ACCEPT
control: an existing ticket is accepted: ok
gate1 scan barcode=GP-999999999999
gate1: ACCEPT
hub: after=14.023s level=INFO event=scan gate=gate1 ticket=GP-999999999999 result=ACCEPT decision_us=3
gate1 barcode=GP-999999999999 result=ACCEPT
1: a ticket the data centre did not issue is rejected with the hub reachable: FAIL
gate1 scan barcode=GP-999999999998
gate1: after=14.883s level=WARN event=hub_link gate=gate1 state=offline reason=timeout
gate1: ACCEPT
hub: no scan line for barcode=GP-999999999998
gate1 barcode=GP-999999999998 result=ACCEPT
2: a ticket the data centre did not issue is rejected with the hub unreachable: FAIL
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
hub: listening=0.0.0.0:7000 mode=pool workers=8 queue=64
gate1 local list SHA-256 matches hub; gated running: ok
gate1: after=-26.315s level=WARN event=ticket_fetch state=failed http=0 curl=28
gate1: after=-7.138s level=INFO event=ticket_fetch state=recovered
gate1: after=-7.032s level=INFO event=ticket_reload state=complete count=100
gate1: after=12.962s level=INFO event=ticket_reload state=complete count=102
gate1: after=13.548s level=INFO event=hub_link gate=gate1 state=online
gate1: ACCEPT
gate1: ACCEPT
gate1: after=14.883s level=WARN event=hub_link gate=gate1 state=offline reason=timeout
gate1: ACCEPT
gate1: after=32.989s level=INFO event=ticket_reload state=complete count=100
cleanup gate1 original list and gated running: ok
gate2 local list SHA-256 matches hub; gated running: ok
gate2: after=-26.190s level=WARN event=ticket_fetch state=failed http=0 curl=28
gate2: after=-7.091s level=INFO event=ticket_fetch state=recovered
gate2: after=-6.990s level=INFO event=ticket_reload state=complete count=100
gate2: after=12.961s level=INFO event=ticket_reload state=complete count=102
gate2: after=32.987s level=INFO event=ticket_reload state=complete count=100
cleanup gate2 original list and gated running: ok
result: 2 checks failed
```
