# Status stall behind a path-MTU black hole, 2026-10-30

- Run by: Noah Williams
- Commit: `ce780c5179d31ec39cc174fa7706692704bacd5a` (`test(lab): show a north gate behind a path-MTU black hole holds the TLS status port`) for the first block; `240c86545b3a3851549b1fe55c0019ec7065dafb` (`fix(gate-hub): serve the TLS status port from four workers`) for the second block
- Commands, from the repository root: `sh lab/status-stall-blackhole.sh`; in a fresh venue lab, first on the test commit, then on the fix
- Output: First block: the run on the test commit (exit status 1). Second block: the run on the fix.

The output lines are shown as printed.
输出各行照原样列出。

```text
fault: router eth0 mtu=1400, fragmentation-needed not sent
hub served list: 20003 tickets, 3489406 bytes
8444 status probes: 302, longest wait: 6.06 s
8444 status waited 6.05 s at 18:28:23
8444 status waited 6.06 s at 18:28:43
8444 status waited 6.04 s at 18:29:03
hub status_client lines since drill start (time= removed):
level=WARN event=status_client state=timeout peer=10.77.11.12 held_ms=6143
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.10.12
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.11.11
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.10.11
level=WARN event=status_client state=timeout peer=10.77.11.12 held_ms=6156
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.10.11
level=WARN event=status_client state=timeout peer=10.77.11.12 held_ms=6122
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.10.11
gate1 ticket_fetch lines since drill start (time= removed):
level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout phase=tls received=0 expected=unknown
gate1 new list: not installed within 60 s
gate2 ticket_fetch lines since drill start (time= removed):
level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout phase=tls received=0 expected=unknown
level=INFO event=ticket_fetch state=recovered
gate2 new list: installed 58 s after hub
8081 status: HTTP 200 in 0.000163 s
result: 8444 held for 6.06 s while a north gate's download was lost; gate1 waited behind it
cleanup: gate1 probe stopped ok
cleanup: router mtu 1500 ok
cleanup: fragmentation-needed rule restored ok
cleanup: router OUTPUT restored ok
cleanup: data centre extra tickets restored ok
cleanup: hub original list installed ok
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
cleanup: hub restarted and /status ready ok
cleanup: gate1 original list installed ok
cleanup: gate2 original list installed ok
cleanup: north1 original list installed ok
cleanup: north2 original list installed ok
cleanup: backup=lab/keys/generated/.status-stall-blackhole.fABQW8
```

```text
fault: router eth4 mtu=1400, fragmentation-needed not sent
hub served list: 20003 tickets, 3489406 bytes
8444 status probes: 401, longest wait: 0.06 s
hub status_client lines since drill start (time= removed):
level=WARN event=status_client state=timeout peer=10.77.11.11 held_ms=6106
level=WARN event=status_client state=timeout peer=10.77.11.12 held_ms=6157
level=WARN event=status_client state=timeout peer=10.77.11.12 held_ms=6162
level=WARN event=status_client state=timeout peer=10.77.11.11 held_ms=6157
gate1 ticket_fetch lines since drill start (time= removed):
none
gate1 new list: installed 18 s after hub
gate2 ticket_fetch lines since drill start (time= removed):
none
gate2 new list: installed 18 s after hub
8081 status: HTTP 200 in 0.000156 s
result: 8444 answered within 1 s
cleanup: gate1 probe stopped ok
cleanup: router mtu 1500 ok
cleanup: fragmentation-needed rule restored ok
cleanup: router OUTPUT restored ok
cleanup: data centre extra tickets restored ok
cleanup: hub original list installed ok
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
cleanup: hub restarted and /status ready ok
cleanup: gate1 original list installed ok
cleanup: gate2 original list installed ok
cleanup: north1 original list installed ok
cleanup: north2 original list installed ok
```
