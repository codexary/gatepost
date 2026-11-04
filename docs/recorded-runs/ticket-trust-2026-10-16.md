# Ticket trust, 2026-10-16

- Run by: Noah Williams
- Commit: `ed97fc5cafbb59091df8a7c54516428b0d37a240` (`test(lab): check ticket-trust results by the gate's rejection reason`)
- Commands, from the repository root: `sh lab/ticket-trust.sh`
- Output: the output of `sh lab/ticket-trust.sh`.

The output lines are shown as printed.
输出各行照原样列出。

```text
kernel=Linux 7.0.14-linuxkit aarch64
gate1 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate1: after=-26.155s level=WARN event=ticket_fetch state=failed http=0 curl=28
gate1: after=-6.922s level=INFO event=ticket_fetch state=recovered
gate1: after=-6.816s level=INFO event=ticket_reload state=complete count=100
gate1 signed mode: GATEPOST_PUBLIC_KEYS readable; GATEPOST_EVENT_ID set; key-id=season1
gate1 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate1: after=0.662s level=INFO event=ticket_reload state=complete count=100
gate2 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate2: after=-26.282s level=WARN event=ticket_fetch state=failed http=0 curl=28
gate2: after=-6.886s level=INFO event=ticket_fetch state=recovered
gate2: after=-6.780s level=INFO event=ticket_reload state=complete count=100
gate2 signed mode: GATEPOST_PUBLIC_KEYS readable; GATEPOST_EVENT_ID set; key-id=season1
gate2 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate2: after=1.476s level=INFO event=ticket_reload state=complete count=100
readiness: ok
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
hub: listening=0.0.0.0:7000 mode=pool workers=8 queue=64
gate1 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate1: after=13.190s level=INFO event=ticket_reload state=complete count=103
gate1 installs the changed list: ok
gate1 scan ticket=GP-000000000000 (control)
gate1: ACCEPT
gate1: after=13.902s level=INFO event=hub_link gate=gate1 state=online
hub: after=13.902s level=INFO event=scan gate=gate1 ticket=GP-000000000000 result=ACCEPT decision_us=241
gate1 ticket=GP-000000000000 result=ACCEPT reason= (control)
control: a signed ticket for this event is accepted: ok
gate1 scan ticket=GP-999999999999 (not issued by the data centre)
gate1: REJECT
gate1: after=14.412s level=INFO event=scan gate=gate1 ticket=GP-999999999999 result=REJECT reason=malformed
hub: no scan line for ticket=GP-999999999999
gate1 ticket=GP-999999999999 result=REJECT reason=malformed (not issued by the data centre)
1: a ticket the data centre did not issue is rejected with the hub reachable: ok
gate1 scan ticket=GP-000000000000 (seat changed after signing)
gate1: after=14.917s level=INFO event=scan gate=gate1 ticket=GP-000000000000 result=REJECT reason=signature_invalid
gate1: REJECT
hub: no scan line for ticket=GP-000000000000
gate1 ticket=GP-000000000000 result=REJECT reason=signature_invalid (seat changed after signing)
3: a changed signed part is rejected with the hub reachable: ok
gate1 scan ticket=GP-000000000000 (signed for event8)
gate1: after=15.415s level=INFO event=scan gate=gate1 ticket=GP-000000000000 result=REJECT reason=event_mismatch
gate1: REJECT
hub: no scan line for ticket=GP-000000000000
gate1 ticket=GP-000000000000 result=REJECT reason=event_mismatch (signed for event8)
5: a ticket for event8 is rejected with the hub reachable: ok
gate1 scan ticket=GP-000000000000 (control)
gate1: after=16.335s level=WARN event=hub_link gate=gate1 state=offline reason=timeout
gate1: after=16.335s level=INFO event=scan gate=gate1 ticket=GP-000000000000 result=REJECT reason=already_used
gate1: REJECT
hub: no scan line for ticket=GP-000000000000
gate1 ticket=GP-000000000000 result=REJECT reason=already_used (control)
gate1 goes offline: ok
gate1 scan ticket=GP-999999999999 (not issued by the data centre)
gate1: after=16.897s level=INFO event=scan gate=gate1 ticket=GP-999999999999 result=REJECT reason=malformed
gate1: REJECT
hub: no scan line for ticket=GP-999999999999
gate1 ticket=GP-999999999999 result=REJECT reason=malformed (not issued by the data centre)
2: a ticket the data centre did not issue is rejected with the hub unreachable: ok
gate1 scan ticket=GP-000000000000 (seat changed after signing)
gate1: after=17.446s level=INFO event=scan gate=gate1 ticket=GP-000000000000 result=REJECT reason=signature_invalid
gate1: REJECT
hub: no scan line for ticket=GP-000000000000
gate1 ticket=GP-000000000000 result=REJECT reason=signature_invalid (seat changed after signing)
4: a changed signed part is rejected with the hub unreachable: ok
gate1 scan ticket=GP-000000000000 (signed for event8)
gate1: after=17.964s level=INFO event=scan gate=gate1 ticket=GP-000000000000 result=REJECT reason=event_mismatch
gate1: REJECT
hub: no scan line for ticket=GP-000000000000
gate1 ticket=GP-000000000000 result=REJECT reason=event_mismatch (signed for event8)
6: a ticket for event8 is rejected with the hub unreachable: ok
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
hub: listening=0.0.0.0:7000 mode=pool workers=8 queue=64
gate1 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate1: after=22.271s level=INFO event=ticket_reload state=complete count=103
gate1: after=33.269s level=INFO event=ticket_reload state=complete count=100
cleanup gate1 original list and gated running: ok
gate2 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate2: after=33.251s level=INFO event=ticket_reload state=complete count=100
gate2: after=33.698s level=INFO event=ticket_reload state=complete count=100
cleanup gate2 original list and gated running: ok
result: 0 checks failed
```
