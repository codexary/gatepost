# Gate certificate renewal, 2026-10-23

- Run by: Fatima Zahra
- Commit: `b7676e0f5e640986346d3f002f3dc3364a40ce6c` (`docs(adr): record device certificates and mutual TLS`)
- Commands, from the repository root: the steps of the certificate renewal runbook: `openssl x509 -in issuer/venue.crt -noout -enddate -checkend 7776000`, the new key, request and certificate for gate1, `openssl verify -CAfile gate1/ca.pem -untrusted issuer/venue.crt renew/gate1.crt` with the `openssl x509 -noout -enddate -ext subjectAltName,extendedKeyUsage` checks, the swap of `gate1/chain.pem` and `gate1/key.pem` (all inside `docker run --rm -i --user "$(id -u):$(id -g)" -v "$PWD/lab/keys/generated/tls:/tls" -w /tls gatepost-build:current sh`), then `docker compose -f lab/compose.yaml restart gate1`, a scan on gate1, then `docker compose -f lab/compose.yaml logs --no-log-prefix --since "$since" gate1`, then `docker compose -f lab/compose.yaml exec -T hub curl -fsS -H 'Host: hub.venue.lan' http://10.77.20.10:8081/metrics | grep '^gatepost_tls_handshake_failures_total'`, then `ls lab/keys/generated/tls/gate1`; in the venue lab with gate1's leaf certificate expired; before the renewal the log loop and metrics of the expired state are read as in the expired-certificate drill
- Output: The expired state (log lines and counters), then the outputs of the renewal steps, the restart of gate1, its log after the restart, the counters, and the files left in `gate1/`.

Log lines omit the leading `time=` field. Only some of the output lines are shown.
日志省去行首的 `time=` 字段。只列出部分输出行。

```text
Certificate will not expire
Certificate request self-signature ok
subject=CN = Gatepost TEST ONLY gate1
renew/gate1.crt: OK
X509v3 Extended Key Usage: 
    TLS Web Client Authentication
X509v3 Subject Alternative Name: 
    URI:urn:elsworne:gatepost:gate:gate1
X509v3 Extended Key Usage: 
    TLS Web Client Authentication
X509v3 Subject Alternative Name: 
    URI:urn:elsworne:gatepost:gate:gate1
level=INFO event=hub_transport gate=gate1 state=tls
level=INFO event=address_watch interface=eth0 state=watching
level=INFO event=hub_link gate=gate1 state=online
ACCEPT
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_expired"} 48
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_not_yet_valid"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_untrusted"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_invalid"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="no_certificate"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="rejected_by_peer"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="protocol"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="timeout"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_expired"} 2
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_not_yet_valid"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_untrusted"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_invalid"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="no_certificate"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="rejected_by_peer"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="protocol"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="timeout"} 0
```
