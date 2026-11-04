# Ticket trust, 2026-10-14

- Run by: Noah Williams
- Commit: `8a3db9efe20e159ac4d5f6283fc11ffd75d9ebe6` (`feat(lab): run the venue gates on signed tickets`)
- Commands, from the repository root: `sh lab/keys.sh`, then `sh lab/ticket-trust.sh`
- Output: the output of `sh lab/ticket-trust.sh`.

The output lines are shown as printed.
输出各行照原样列出。

```text
kernel=Linux 7.0.14-linuxkit aarch64
gate1 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate1: after=-26.282s level=WARN event=ticket_fetch state=failed http=0 curl=28
gate1: after=-7.059s level=INFO event=ticket_fetch state=recovered
gate1: after=-6.957s level=INFO event=ticket_reload state=complete count=100
gate1 signed mode: GATEPOST_PUBLIC_KEYS readable; GATEPOST_EVENT_ID set; key-id=season1
gate1 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate1: after=0.732s level=INFO event=ticket_reload state=complete count=100
gate2 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate2: after=-26.408s level=WARN event=ticket_fetch state=failed http=0 curl=28
gate2: after=-7.060s level=INFO event=ticket_fetch state=recovered
gate2: after=-6.957s level=INFO event=ticket_reload state=complete count=100
gate2 signed mode: GATEPOST_PUBLIC_KEYS readable; GATEPOST_EVENT_ID set; key-id=season1
gate2 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate2: after=1.601s level=INFO event=ticket_reload state=complete count=100
readiness: ok
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
hub: listening=0.0.0.0:7000 mode=pool workers=8 queue=64
gate1 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate1: after=13.012s level=INFO event=ticket_reload state=complete count=103
gate1 installs the changed list: ok
gate1 scan barcode=GP1|season1|event7|GP-000000000000|seat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603
gate1: ACCEPT
gate1: after=13.852s level=INFO event=hub_link gate=gate1 state=online
hub: after=13.851s level=INFO event=scan gate=gate1 ticket=GP1|season1|event7|GP-000000000000|seat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603 result=ACCEPT decision_us=4
gate1 barcode=GP1|season1|event7|GP-000000000000|seat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603 result=ACCEPT
control: a signed ticket for this event is accepted: ok
gate1 scan barcode=GP-999999999999
gate1: REJECT
hub: no scan line for barcode=GP-999999999999
gate1 barcode=GP-999999999999 result=REJECT
1: a ticket the data centre did not issue is rejected with the hub reachable: ok
gate1 scan barcode=GP1|season1|event7|GP-000000000000|xeat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603
gate1: REJECT
hub: no scan line for barcode=GP1|season1|event7|GP-000000000000|xeat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603
gate1 barcode=GP1|season1|event7|GP-000000000000|xeat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603 result=REJECT
3: a changed signed part is rejected with the hub reachable: ok
gate1 scan barcode=GP1|season1|event8|GP-000000000000|seat-0|1f7c3f9063d5872dc61c9537400b9ea62faddfe612390812fa415b8a4199c906748c3299523a26818f44882acc5b33a2553ddf776aede93bfe904e8d099cdf01
gate1: REJECT
hub: no scan line for barcode=GP1|season1|event8|GP-000000000000|seat-0|1f7c3f9063d5872dc61c9537400b9ea62faddfe612390812fa415b8a4199c906748c3299523a26818f44882acc5b33a2553ddf776aede93bfe904e8d099cdf01
gate1 barcode=GP1|season1|event8|GP-000000000000|seat-0|1f7c3f9063d5872dc61c9537400b9ea62faddfe612390812fa415b8a4199c906748c3299523a26818f44882acc5b33a2553ddf776aede93bfe904e8d099cdf01 result=REJECT
5: a ticket for event8 is rejected with the hub reachable: ok
gate1 scan barcode=GP1|season1|event7|GP-000000000000|seat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603
gate1: REJECT
gate1: after=16.500s level=WARN event=hub_link gate=gate1 state=offline reason=timeout
hub: no scan line for barcode=GP1|season1|event7|GP-000000000000|seat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603
gate1 barcode=GP1|season1|event7|GP-000000000000|seat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603 result=REJECT
gate1 goes offline: ok
gate1 scan barcode=GP-999999999999
gate1: REJECT
hub: no scan line for barcode=GP-999999999999
gate1 barcode=GP-999999999999 result=REJECT
2: a ticket the data centre did not issue is rejected with the hub unreachable: ok
gate1 scan barcode=GP1|season1|event7|GP-000000000000|xeat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603
gate1: REJECT
hub: no scan line for barcode=GP1|season1|event7|GP-000000000000|xeat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603
gate1 barcode=GP1|season1|event7|GP-000000000000|xeat-0|6965c5b663b86ddd2b6c98fd5438363602a6fc918115b62e1b5052304ae8575f266b99baaa01fbb62db84fad5aba67db757a083daf9394fdd118dacaa269b603 result=REJECT
4: a changed signed part is rejected with the hub unreachable: ok
gate1 scan barcode=GP1|season1|event8|GP-000000000000|seat-0|1f7c3f9063d5872dc61c9537400b9ea62faddfe612390812fa415b8a4199c906748c3299523a26818f44882acc5b33a2553ddf776aede93bfe904e8d099cdf01
gate1: REJECT
hub: no scan line for barcode=GP1|season1|event8|GP-000000000000|seat-0|1f7c3f9063d5872dc61c9537400b9ea62faddfe612390812fa415b8a4199c906748c3299523a26818f44882acc5b33a2553ddf776aede93bfe904e8d099cdf01
gate1 barcode=GP1|season1|event8|GP-000000000000|seat-0|1f7c3f9063d5872dc61c9537400b9ea62faddfe612390812fa415b8a4199c906748c3299523a26818f44882acc5b33a2553ddf776aede93bfe904e8d099cdf01 result=REJECT
6: a ticket for event8 is rejected with the hub unreachable: ok
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
hub: listening=0.0.0.0:7000 mode=pool workers=8 queue=64
gate1 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate1: after=22.262s level=INFO event=ticket_reload state=complete count=103
gate1: after=32.969s level=INFO event=ticket_reload state=complete count=100
cleanup gate1 original list and gated running: ok
gate2 local list SHA-256 matches hub; gated running; hub port reachable: ok
gate2: after=33.023s level=INFO event=ticket_reload state=complete count=100
gate2: after=33.432s level=INFO event=ticket_reload state=complete count=100
cleanup gate2 original list and gated running: ok
result: 0 checks failed
```
