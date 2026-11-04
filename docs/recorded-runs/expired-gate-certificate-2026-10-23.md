# Expired gate certificate, 2026-10-23

- Run by: Mateo Rossi
- Commit: `01caba5068a32b3942f429af8763b319974caed5` (`fix(gated): name the hub's rejection when it arrives after the handshake`)
- Commands, from the repository root: `docker compose -f lab/compose.yaml exec -T gate1 sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$(sed -n 11p lab/keys/generated/tickets.txt)"`, then `for svc in hub gate1 gate2; do printf '### %s\n' "$svc"; docker compose -f lab/compose.yaml logs --no-color --no-log-prefix "$svc" | grep -aE 'event=(hub_link|ticket_fetch|tls_handshake|tls_certificate|dc_sync|dc_link|status_client) ' | sed 's/^time=[0-9]* //' | sort | uniq -c; done`, then `docker compose -f lab/compose.yaml exec -T hub curl -fsS -H 'Host: hub.venue.lan' http://10.77.20.10:8081/metrics | grep '^gatepost_tls_handshake_failures_total' | grep -v '} 0$'`; with gate1's leaf certificate replaced by an expired one; the scan command is run four times, with tickets 11 and 12 on gate1 and on gate2, and the metrics are read twice, 25 s apart
- Output: Log lines per service (counted, with the time field removed by the command), then the handshake-failure counters before and after the 25 s.

The output lines are shown as printed.
输出各行照原样列出。

```text
### hub
   1 level=INFO event=dc_link state=connected address=10.77.30.10
   1 level=INFO event=dc_sync state=available
   1 level=WARN event=status_client state=handshake_failed reason=certificate_expired peer=10.77.10.11
   1 level=WARN event=tls_handshake state=failed reason=certificate_expired peer=10.77.10.11
### gate1
   1 level=ERROR event=tls_certificate state=expired
   1 level=WARN event=hub_link gate=gate1 state=offline reason=rejected_by_peer
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
   1 level=WARN event=ticket_fetch state=failed http=0 curl=56 reason=connection
### gate2
   1 level=INFO event=hub_link gate=gate2 state=online
   1 level=INFO event=ticket_fetch state=recovered
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_expired"} 22
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_expired"} 1
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_expired"} 47
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_expired"} 2
```
