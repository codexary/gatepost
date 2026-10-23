English | [简体中文](0019-authenticate-devices-with-mutual-tls.zh-CN.md)

# ADR 0019: Authenticate devices with mutual TLS

- Status: Accepted
- Date: 2026-10-23
- Decision makers: Ingrid Larsen, Ben Carter, Mateo Rossi
- Consulted: Aisha Rahman (security review and the second-HELLO question), Wang Hao (data-centre client certificate and sync host), Yuki Tanaka (private CA and lab wiring), Fatima Zahra (renewal runbook review)

## Context

ADR 0018 left device transport and identity open. On Monday, October 19, Noah Williams's `test(lab): show that ticket lists and gate frames cross the venue network in the clear` showed the whole signed list readable on 8081 and gate frames readable on 7000. Yuki Tanaka, with Aisha Rahman, added a private CA in `feat(lab): issue test device certificates from a private CA`; Ben Carter made the gate port require certificates in `feat(gate-hub): accept device certificates on the gate port`.

On Tuesday, October 20, Mateo Rossi connected `gated` over TLS and changed list downloads to HTTPS in `feat(gated): connect to the hub over TLS with the gate's certificate` and `fix(gated): send hub requests without Nagle delays and close TLS with close_notify`, followed by `feat(gated): download ticket lists over HTTPS once TLS is configured`. Ben added the TLS status port in `feat(gate-hub): serve ticket lists over TLS on port 8444`, stopped issuing unused session tickets in `fix(gate-hub): stop issuing unused session tickets on the gate port and close TLS cleanly`, and confined lists to that port in `fix(gate-hub): serve ticket lists only over TLS once device certificates are configured`. Noah wired the lab in `feat(lab): run the gate port on device certificates`. Wang Hao, with Ben, added the hub's client certificate on top of the data-centre address rule in `feat(security): require the hub's client certificate for data-centre sync`.

On Wednesday, October 21, Yuki made production binaries require credentials and gave each service only its own mount in `feat(security): require device certificates outside test builds`. Noah's `test(lab): check device identity across the venue` checked identities and the socket exchange before and after TLS.

On Thursday, October 22, Noah's `test(gate-hub): show that silent connections on the gate port hold every worker` found that silent connections could occupy all eight workers; Ben bounded handshakes, reads and writes in `fix(gate-hub): put deadlines on gate-port handshakes, reads and writes`. Aisha asked whether a second `HELLO` could rename a connection's gate. Ben reproduced it in `test(gate-hub): show that a second HELLO renames the connection's gate` and checked every `HELLO` against the certificate in `fix(gate-hub): check every HELLO against the device certificate`. Wang Hao aligned sync with the probed host in `fix(gate-hub): sync from the host the data-centre probe checks`. Noah's `test(gated): expect the certificate reason when the hub's certificate has expired` found only `reason=tls_handshake`; Mateo, with Ben, added certificate reasons and the startup check in `fix(security): log why device TLS handshakes fail`.

On Friday, October 23, Ben made `keys.sh` reject a retained set expiring within seven days in `feat(lab): refuse device certificates that are about to expire`. While rehearsing renewal, he found that an expired gate certificate made the gate report `reason=timeout`: with TLS 1.3, the hub's rejection arrives after the handshake. Mateo fixed the first-request diagnosis in `fix(gated): name the hub's rejection when it arrives after the handshake`. Ben wrote `docs(runbook): renew a device certificate`, reviewed by Fatima. Ingrid, Ben and Mateo accepted this decision.

## Decision

1. Use a private CA: keep the root key offline, issue through a venue intermediate, and give each device a leaf with role-specific extended key usage. A gate's URI SAN names its gate id.
2. Run only TLS 1.3 on the hub's gate port 7000. Require a gate certificate, derive the gate id from it, and check the first and every later `HELLO` against it. Gates present their own certificate and verify the hub under the fixed name `hub.venue.lan`.
3. Once device certificates are configured, serve ticket lists only on 8444 over mutual TLS; 8081 continues to serve `/status` and `/metrics`, but returns 404 for `/tickets`. The hub presents its certificate to the data centre on 8443, in addition to the existing source-address rule.
4. Production `gate-hub` and `gated --hub` refuse to start without TLS credentials. Plaintext remains in the separately built `-test` targets. Each lab service mounts only its own certificate, private key and trust anchor.
5. Give each gate-port connection a 1000 ms handshake deadline, each request a 10000 ms deadline, and each reply a 1000 ms deadline.
6. Name TLS failure reasons on gate links and hub listeners. Log a listener's failure once per peer IPv4 and reason until the reason changes or a handshake succeeds; count every failed handshake in `gatepost_tls_handshake_failures_total`. At startup, log an expired or not-yet-valid own certificate as `tls_certificate` while continuing to run.
7. Renew a device certificate by the runbook and restart that program to apply it. In the lab, `keys.sh` refuses a retained certificate set with any certificate expiring within seven days.

## Options considered

- Keep the data centre's source-address allowlist from [ADR 0017](0017-add-a-backup-exit.md) alone: retained for the data centre, but it does not identify a device. `feat(security): require the hub's client certificate for data-centre sync` added the hub certificate on top.
- Fall back to plaintext when credentials are missing: allowed during lab migration, then refused outside test builds by `feat(security): require device certificates outside test builds`.
- Resume TLS sessions: not used. Gates disable their session cache and make a full handshake for each RPC; `fix(gate-hub): stop issuing unused session tickets on the gate port and close TLS cleanly` stopped the hub issuing tickets they never use. The measured connection initially took about 42 ms from SYN to close. After the gate request and hub ticket changes, five link-check connections measured:

  | Connection | SYN to last packet (ms) |
  |---|---:|
  | 1 | 1.8 |
  | 2 | 6.3 |
  | 3 | 5.9 |
  | 4 | 2.5 |
  | 5 | 4.6 |

  These are venue-lab measurements in Docker on an Ubuntu 24.04 aarch64 virtual machine (6 CPUs, 12 GB of memory, kernel `6.8.0-151-generic`) on one host, not venue hardware.
- Log every failed handshake: `fix(security): log why device TLS handshakes fail` chose one line per peer and reason. With an expired hub certificate, two gates had produced about two lines a second; the counter retains every failure.

## Consequences and known limits

1. There is no CRL or OCSP check. A stolen certificate remains usable until it expires.
2. There is no scheduled expiry check. Lab `keys.sh` checks a retained set for seven days; each program checks its own certificate once at startup, logs `tls_certificate state=expired|not_yet_valid`, and keeps running. Expiry while running appears only when connections fail. If the data centre rejects an expired hub certificate, curl reports code 56, so `dc_sync` can report only `reason=connection`.
3. Deadlines bound each step of a gate-port connection: 1 s for the handshake, 10 s to receive each request and 1 s to send each reply. Nothing limits a connection's total length or the number of connections per gate or per source address. A host without a certificate holds a worker for at most 1 s per connection, but by opening new connections it can still keep all 8 workers busy. A host with a gate's certificate and private key keeps a worker for as long as it sends a request within every 10 s; `HELLO`, `CONFIG` and `LOOKUP` need no MAC, so the certificate and key alone are enough (see 4), and 8 such connections hold the whole pool. The test checks a fixed set of 8 silent connections with a margin; it does not test continuous reconnection.
4. Someone holding a gate's certificate and private key completes TLS as that gate and can send `HELLO` and `CONFIG`, making the hub treat it as online, and `LOOKUP`, which needs no MAC, and can keep a worker as long as it keeps sending them (see 3); every `HELLO` still has to match the certificate. When the hub has gate MACs configured, scans and offline reports also need that gate's MAC key: a scan without it is refused with `reason=mac_missing`, one with a wrong MAC with `reason=mac_invalid`. On a gate, the certificate, private key and MAC key sit on the same device, so compromising it usually exposes all three.
5. Gate MAC keys still have no key id and cannot be rotated without replacing them on the hub and gate together, as in ADR 0018.
6. The hub still does not verify ticket signatures or the event; it relies on the gate's checks, as in ADR 0018.
7. Hub failure lines are de-duplicated by peer IPv4. Gates behind one NAT address share one line per reason, while the counter counts every failure. With more than 64 failing peers on one listener, the table evicts old entries and repeat failures can be logged again; the hub's per-gate metrics are likewise sized for 64 gates.
8. With TLS 1.3, a gate whose certificate the hub rejects learns that only on its first request after the handshake, on the next scan or link check. Before that request, the gate has no rejection diagnostic.
9. A gate checks the hub by `hub.venue.lan` regardless of its `--hub` address. The venue intermediate must not issue that name to another service; leaf EKUs are split by role.
10. Renewal requires a restart. There is no certificate reload.
