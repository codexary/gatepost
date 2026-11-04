# TLS failure reasons, 2026-10-22

- Run by: Noah Williams
- Commit: `04208a0080bddc7ce19f2c9363bed80d75f09cdc` (`test(gated): expect the certificate reason when the hub's certificate has expired`) for the first block; `933449f63c431859aa697b45943d9b4d961309e0` (`fix(security): log why device TLS handshakes fail`) for the second and third blocks
- Commands, from the repository root: `ctest --preset debug -R "^tls_failure_reasons$" -V`, then `for svc in hub gate1 gate2; do printf '### %s\n' "$svc"; docker compose -f lab/compose.yaml logs --no-color --no-log-prefix "$svc" | grep -aE 'event=(hub_link|ticket_fetch|tls_handshake|tls_certificate|dc_sync|dc_link|status_client) ' | sed 's/^time=[0-9]* //' | sort | uniq -c; done`, then `docker compose -f lab/compose.yaml exec -T hub curl -fsS -H 'Host: hub.venue.lan' http://10.77.20.10:8081/metrics | grep '^gatepost_tls_handshake_failures_total' | grep -v '} 0$'`; `ctest` in the build container, first on the test commit, then on the fix; then, on the fix, the venue lab with the hub's certificate replaced by an expired one, scans sent to gate1 and gate2, the log loop and the metrics read 25 s apart, and again after the valid certificate was restored and the hub restarted
- Output: First block: `ctest` on the test commit. Second block: `ctest` on the fix. Third block: the lab run.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
17: case gate_hub_expired: fails as today: 1 current line(s)
17:   level=WARN event=hub_link gate=gate1 state=offline reason=tls_handshake
17: case dc_sync_expired: fails as today: 1 current line(s)
17:   level=INFO event=dc_sync_attempt attempt=1 offset=0 status=0 curl=56 restart=0
17:   level=INFO event=dc_sync_attempt attempt=1 offset=0 status=0 curl=56 restart=0
17:   level=ERROR event=dc_sync state=failed
17: case startup_hub: fails as today: 0 current line(s)
17: case hub_gate_expired: fails as today: 2 line(s) after two expired, 3 in all, valid accepted=True, counter=None
17:   level=WARN event=tls_handshake state=failed
17:   level=WARN event=tls_handshake state=failed
17:   level=WARN event=tls_handshake state=failed
17: case status_peer: fails as today: no reason, peer=127.0.0.1
17:   level=WARN event=status_client state=handshake_failed peer=127.0.0.1
17: case hub_gate_untrusted: fails as today: 1 current line(s)
17:   level=WARN event=tls_handshake state=failed
17: case startup_gated: fails as today: 0 current line(s)
17: result: TLS failure logs give no certificate reason
```

```text
17: case gate_hub_expired: pass: 1 expected line(s)
17:   level=WARN event=hub_link gate=gate1 state=offline reason=certificate_expired
17: case dc_sync_expired: pass: 1 expected line(s)
17:   level=INFO event=dc_sync_attempt attempt=1 offset=0 status=0 curl=56 restart=0
17:   level=INFO event=dc_sync_attempt attempt=1 offset=0 status=0 curl=56 restart=0
17:   level=ERROR event=dc_sync state=failed reason=connection
17: case startup_hub: pass: 1 expected line(s)
17:   level=ERROR event=tls_certificate state=expired
17: case hub_gate_expired: pass: 1 line(s) after two expired, 2 in all, valid accepted=True, counter=3.0
17:   level=WARN event=tls_handshake state=failed reason=certificate_expired peer=127.0.0.1
17:   level=WARN event=tls_handshake state=failed reason=certificate_expired peer=127.0.0.1
17: case status_peer: pass: peer=127.0.0.1
17:   level=WARN event=status_client state=handshake_failed reason=no_certificate peer=127.0.0.1
17: case hub_gate_untrusted: pass: 1 failed handshake
17:   level=WARN event=tls_handshake state=failed reason=certificate_untrusted peer=127.0.0.1
17: case startup_gated: pass: 1 expected line(s)
17:   level=ERROR event=tls_certificate state=expired
17: result: TLS failure logs give the certificate reason
```

```text
### hub
   1 level=ERROR event=dc_sync state=failed reason=connection
   1 level=ERROR event=tls_certificate state=expired
   1 level=INFO event=dc_link state=connected address=10.77.30.10
   1 level=WARN event=status_client state=handshake_failed reason=rejected_by_peer peer=10.77.10.11
   1 level=WARN event=status_client state=handshake_failed reason=rejected_by_peer peer=10.77.10.12
   1 level=WARN event=tls_handshake state=failed reason=rejected_by_peer peer=10.77.10.11
   1 level=WARN event=tls_handshake state=failed reason=rejected_by_peer peer=10.77.10.12
### gate1
   1 level=WARN event=hub_link gate=gate1 state=offline reason=certificate_expired
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
   1 level=WARN event=ticket_fetch state=failed http=0 curl=60 reason=tls_certificate
### gate2
   1 level=WARN event=hub_link gate=gate2 state=offline reason=certificate_expired
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
   1 level=WARN event=ticket_fetch state=failed http=0 curl=60 reason=tls_certificate
gatepost_tls_handshake_failures_total{listener="gate",reason="rejected_by_peer"} 54
gatepost_tls_handshake_failures_total{listener="status",reason="rejected_by_peer"} 2
gatepost_tls_handshake_failures_total{listener="gate",reason="rejected_by_peer"} 104
gatepost_tls_handshake_failures_total{listener="status",reason="rejected_by_peer"} 4
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
### hub
   1 * level=INFO event=dc_link state=connected address=10.77.30.10
   1 level=ERROR event=dc_sync state=failed reason=connection
   1 level=ERROR event=tls_certificate state=expired
   1 level=INFO event=dc_link state=connected address=10.77.30.10
   1 level=INFO event=dc_sync state=available
   1 level=WARN event=status_client state=handshake_failed reason=rejected_by_peer peer=10.77.10.11
   1 level=WARN event=status_client state=handshake_failed reason=rejected_by_peer peer=10.77.10.12
   1 level=WARN event=tls_handshake state=failed reason=rejected_by_peer peer=10.77.10.11
   1 level=WARN event=tls_handshake state=failed reason=rejected_by_peer peer=10.77.10.12
### gate1
   1 level=INFO event=hub_link gate=gate1 state=online
   1 level=INFO event=ticket_fetch state=recovered
   1 level=WARN event=hub_link gate=gate1 state=offline reason=certificate_expired
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
   1 level=WARN event=ticket_fetch state=failed http=0 curl=60 reason=tls_certificate
### gate2
   1 level=INFO event=hub_link gate=gate2 state=online
   1 level=INFO event=ticket_fetch state=recovered
   1 level=WARN event=hub_link gate=gate2 state=offline reason=certificate_expired
   1 level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
   1 level=WARN event=ticket_fetch state=failed http=0 curl=60 reason=tls_certificate
```
