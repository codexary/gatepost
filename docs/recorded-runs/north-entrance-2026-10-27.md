# North entrance, 2026-10-27

- Run by: Mateo Rossi
- Commit: `bc5dc08816878c7e508a372d11ceb2f4875db718` (`fix(gated): log the phase and bytes of a failed list download`)
- Commands, from the repository root: `docker compose -f lab/compose.yaml exec router iptables -D OUTPUT -p icmp --icmp-type fragmentation-needed -j ACCEPT`, then `MTU=1400 sh lab/north-entrance.sh`; in a freshly started venue lab
- Output: the output of `MTU=1400 sh lab/north-entrance.sh` (exit status 1).

The output lines are shown as printed.
输出各行照原样列出。

```text
fault: router eth1 mtu=1400
observation: router OUTPUT rules for ICMP
-A OUTPUT -p icmp -m icmp --icmp-type 3 -j DROP
precondition: hub is given a new list and restarted to load it before doors open
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
observation: /tickets counters after hub restart
gatepost_http_requests_total{route="tickets",status="200"} 0
gatepost_http_requests_total{route="tickets",status="206"} 0
gatepost_http_requests_total{route="tickets",status="304"} 0
gatepost_http_requests_total{route="tickets",status="400"} 0
gatepost_http_requests_total{route="tickets",status="403"} 0
gatepost_http_requests_total{route="tickets",status="404"} 0
gatepost_http_requests_total{route="tickets",status="405"} 0
gatepost_http_requests_total{route="tickets",status="416"} 0
gatepost_http_requests_total{route="tickets",status="503"} 0
gatepost_http_requests_total{route="tickets",status="500"} 0
scan: north1 ticket=GP-900000000001
scan: north1 ticket=GP-900000000001 result=REJECT reason=not_in_list
observation: at opening north1 scans GP-900000000001: REJECT not_in_list
scan: north1 ticket=GP-000000000000
scan: north1 ticket=GP-000000000000 result=ACCEPT reason=
north1 hub_link: online
scan: gate1 ticket=GP-900000000002
scan: gate1 ticket=GP-900000000002 result=ACCEPT reason=
scan: north1 ticket=GP-900000000003
scan: north1 ticket=GP-900000000003 result=REJECT reason=not_in_list
observation: north1 post-fault ticket_fetch lines (time removed)
level=WARN event=ticket_fetch state=failed http=200 curl=28 reason=timeout phase=body received=0 expected=17706
observation: /tickets counters at end
gatepost_http_requests_total{route="tickets",status="200"} 12
gatepost_http_requests_total{route="tickets",status="206"} 0
gatepost_http_requests_total{route="tickets",status="304"} 8
gatepost_http_requests_total{route="tickets",status="400"} 0
gatepost_http_requests_total{route="tickets",status="403"} 0
gatepost_http_requests_total{route="tickets",status="404"} 0
gatepost_http_requests_total{route="tickets",status="405"} 0
gatepost_http_requests_total{route="tickets",status="416"} 0
gatepost_http_requests_total{route="tickets",status="503"} 0
gatepost_http_requests_total{route="tickets",status="500"} 0
result: north1 new list FAIL (not installed within 90 s; gate1 installed it)
result: north1 new ticket FAIL (GP-900000000003 not_in_list)
cleanup: router mtu 1500 ok
cleanup: router firewall unchanged ok
cleanup: original list ok
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
cleanup: gate1 online with original list ok
cleanup: gate2 online with original list ok
cleanup: north1 online with original list ok
cleanup: north2 online with original list ok
cleanup: hub route cache ok
```
