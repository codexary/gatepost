English | [简体中文](README.zh-CN.md)

# Venue lab

For optional Prometheus and Grafana services, see [venue monitoring](../docs/operations/monitoring.md). With the venue already running, `sh lab/monitoring-check.sh` verifies the provisioned dashboard and removes only the monitoring services afterward.

The lab runs four gates, including north1 and north2 at the north entrance.

From the repository root, build the image with `./scripts/dev.sh build-image`, then run `sh lab/keys.sh` before starting the lab. It builds and runs `ticket_sign` inside `gatepost-build:current`, creating a test key pair, the `season1` public keyring and 100 signed tickets for `event7` in `lab/keys/generated/`, with file permissions `0600`. Re-running keeps the key pair; use `sh lab/keys.sh --rotate` to replace it. Stop the lab before regenerating files, then recreate its containers. Git and image builds exclude this directory. Real tickets are signed by the data centre; these keys are only for the lab. For ticket signatures, gates mount the public keyring and signed list, and the hub mounts the list. `keys.sh` also creates a separate 32-byte MAC key for each gate in `hub/<gate>.hex` and `gate/<gate>.hex` under the generated directory (0600, preserved unless `--rotate` is used); the hub mounts all gate keys read-only, while each gate mounts only its own.

`keys.sh` also creates a test-only Ed25519 root CA, venue intermediate and device certificates under `lab/keys/generated/tls/`, preserving a complete set unless `--rotate` is used and refusing a partial set. If any certificate in a kept set expires within seven days, it reports the affected files and prints `Device certificates expire within 7 days; stop the lab, run sh lab/keys.sh --rotate, then recreate its containers.` The root key stays in `offline/` and is never mounted; `issuer/` is also never mounted, and each service directory (`hub/`, `gate1/`, `gate2/`, `north1/`, `north2/`, `dc/`, `dc2/`) holds only that service's private key, certificate chain and root trust anchor. The hub and all four gates start with their own device certificates from `lab/keys/generated/tls/`, each mounting only its own directory read-only, so gate traffic on port 7000 uses TLS. For a single-device replacement, see the [device-certificate renewal runbook](../docs/runbooks/renew-device-certificate.md).

Run `sh lab/two-gate-scan.sh` to prepare the keys, start the venue, scan the same signed ticket at two gates and a second ticket at Gate 2, check `ACCEPT`, `REJECT`, `ACCEPT`, and tear down with `down -v`.

For a packet capture, run `sh lab/keys.sh`, `docker compose -f lab/compose.yaml up -d --build`, `sh lab/socket-exchange.sh`, and `docker compose -f lab/compose.yaml down -v`. Use a fresh lab without other scans: the script feeds the third signed barcode and captures gate1's `eth0`. It records the hub log's line count before feeding the barcode, then finds the new `event=scan gate=gate1 ticket=<id>` line. The selected connection must have a `connection_open` before that scan and a matching `connection_close` after it, with `peer=10.77.10.11:<port>` and `gate=gate1` at close. Selection uses the hub log, not packet payload. The gate also opens link-check connections every second; a missing scan, an unclosed connection or more than one possible port makes the script fail rather than guess.

The script writes `tls-connection.pcap` and `tls-connection.txt` under `lab/captures/socket-exchange/`, and refreshes `kernel.txt`, `gate-ss.txt` and `hub-ss.txt`. The text file uses `tshark` to list TLS records: time relative to the first packet, direction, content type and length, without payload bytes. For each record, it uses `tls.record.opaque_type` for encrypted TLS 1.3 records (type 23) and `tls.record.content_type` for plaintext records, preserving record order and pairing each type with its own length. The committed `connection.pcap` was recorded before device TLS; it and `connection.txt` remain unchanged as the plaintext baseline.

For both captures, the script reassembles TCP payload per stream and direction using sequence numbers, removes retransmission overlap and never joins across gaps. It prints yes/no for visible `GTP1`, `gate1` and a barcode (`GP1|` or legacy `GP-` plus 12 digits). For the new capture it also prints whether this scan's ticket id is visible and the number of TLS application-data records in each direction. The extra `after connection duration ms: <N.N>` line measures from the first SYN to the last packet of the selected connection, in milliseconds to one decimal place. It never prints payload bytes, ticket values, MACs or keys. It exits non-zero if any baseline marker is absent, any marker or the scan's ticket id appears after TLS, or either direction has no TLS application data. Capture loss and decoding errors also fail the check. The capture must contain exactly one TCP stream, a SYN from each side, payload in both directions and at least one FIN or RST. The gate sends `close_notify` and FIN, then closes its socket; when the hub sends its `close_notify`, the gate kernel replies with a harmless RST. The hub's FIN may not appear before that RST, so the drills accept either FIN or RST as the end of a connection.

One run printed:

```text
before GTP1 visible: yes
before gate1 visible: yes
before barcode visible: yes
after GTP1 visible: no
after gate1 visible: no
after barcode visible: no
after ticket id visible: no
after TLS application-data gate1->hub: 6
after TLS application-data hub->gate1: 8
after connection duration ms: 3.6
```

The gate's periodic framed `HELLO` and `CONFIG` requests check reachability and drive `LED NET`; CONFIG also reports the installed list version and its confirmation age when available. Scans use the same hub endpoint. A hub that does not answer is abandoned within the 300 ms scan deadline, and local admission continues.

With the lab running, `sh lab/device-tls.sh` first checks that the SHA-256 of the hub’s `/tickets` body matches the data centre’s `/season.txt` ETag, then checks that the staff laptop receives no ticket list from plaintext port 8081 or from TLS port 8444 without a client certificate, and that a capture of a gate scan does not reveal the gate id or ticket id. Both checks now pass. Check 2 requires payload in both directions and at least one FIN or RST in the same TCP stream.

With the lab running, `sh lab/tls/record.sh` writes small text records to `lab/captures/device-tls/`: each device chain's verification result, gate1's TLS 1.3 HELLO and CONFIG replies on 7000, its authenticated ticket-list status and byte count on 8444, the hub's 200 and conditional 304 with ETag from the data-centre stub on 8443, and the hub's `dc_sync` and `dc_link` lines without `time=`. The script fails if an expected reply is missing and does not print keys, barcodes or ticket IDs.

Run `sh lab/status-stall.sh` to stall gate2’s ticket download over TLS on port 8444. By default it uses the data centre’s 20000-ticket season list; set `STALL_EXTRA` to sign and publish that many additional tickets before the stall. With the default `STALL_EXTRA=0`, the season list alone (about 3.5 MB) already holds the hub’s sender in this lab; raise `STALL_EXTRA` only if a faster machine sends the whole list before the stall appears and the drill no longer reports a hold. It prints the served ticket count and byte size, asks `/status` every five seconds on hub port 8081 and gate1 port 8444 with its certificate, and reports the hub send queue and relevant logs. `WATCH` sets the observation time. Cleanup restores the previous data-centre extra file, waits for the hub and checked gates to install the restored list, and removes the network rules.

Run `sh lab/status-stall-blackhole.sh` with all four gates running to remove the router's ICMP fragmentation-needed ACCEPT rule, set the north interface MTU to 1400, and publish three signed tickets through the data centre. For 60 seconds it probes 8444 `/status` from gate1, reports waits over one second, hub and venue-gate logs, whether both venue gates installed the new list, and the hub's 8081 `/status` time. A wait over one second prints the held-listener result and exits 1; otherwise it exits 0, while an environment mismatch or failed cleanup exits 2. Cleanup stops the probe, restores the MTU and exact OUTPUT chain, restores the extra ticket file, restarts the hub to clear learned path MTU, and waits for all four gates to reinstall the original list. On a healthy network, a client that stops reading similarly holds one of the four 8444 workers.

```mermaid
flowchart LR
  gate1[gate1 10.77.10.11] --> router[router 10.77.10.2 / 10.77.20.2] --> hub[hub 10.77.20.10:7000]
  gate2[gate2 10.77.10.12] --> router
  router --> dc[datacentre 10.77.30.10:8080/8443]
  hub --> backup[backup-router 10.77.20.3 / 10.77.30.3] --> dc
```

The hub is only on the staff segment at `10.77.20.10`; traffic between gates and the hub passes through the router in both directions. Compose sets `net.ipv4.ip_forward=1` on both routers; their commands print `/proc/sys/net/ipv4/ip_forward` to check the applied value. Each gate routes the venue prefix through `.10.2`; the hub routes the gate and guest prefixes through `.20.2`. Its data-centre routes use `.20.2` with metric 100 and `.20.3` with metric 400. Hub startup waits for both routers' NAT rules and stops if a route cannot be added.

Services: `router` (fibre), `backup-router` (4G), `hub`, `gate1`, `gate2`, `dhcp`, `guest-phone`, `staff-laptop`, `dns`, `mail`, `dc` and `dc2`.

The hub starts `lab/uplink-watch.sh` in the background to run `ping -m 48 -c 1 -W 1 10.77.30.10` on a one-second cycle by default, checking ICMP replies from the data-centre address, not the API. Mark 48 is `0x30`; policy routing through table 130 keeps these checks on the fibre via `10.77.20.2`, even while ordinary traffic uses 4G. By default, three consecutive unanswered pings switch to 4G and five consecutive replies switch back to fibre. An opposite result resets the streak. `GATEPOST_UPLINK_FAILURES` and `GATEPOST_UPLINK_SUCCESSES` set these positive integer thresholds; startup logs show the values in use, and switch logs show the streak that triggered the change.

Four segments: the gates segment `10.77.10.0/24`; the staff segment `10.77.20.0/24`, for staff devices and the hub; the data-centre segment `10.77.30.0/24`; and the guest segment `10.77.40.0/27`, for vendors' and visitors' devices. The router drops everything from the guest segment to the venue's own `10.77.0.0/16` networks. Gates get `.11` and `.12` from the DHCP server at `10.77.10.53`, reserved by MAC; the dynamic pool is `.100`–`.120`, and Docker's own addresses are in `10.77.10.128/25`. A reservation does not stop a device from typing an address by hand, so other devices must stay off the gates segment; the venue's switch configuration enforces this separation and is not modelled by the lab.

See the [network plan](NETWORK-PLAN.md) for segment assignments and run [`sh lab/venue-network.sh`](venue-network.sh) to record and check the network evidence.

With the lab running, `sh lab/address-conflict.sh` has a laptop on the gates segment take gate1's address and checks gate1 and its path to the hub.

With the lab running, `sh lab/ticket-trust.sh` confirms both gates have public keys and the event configured, then publishes three extra entries through the data centre: an unsigned barcode, a barcode with one signed character changed, and a ticket signed for `event8`. It waits for the hub to install the published list and gate1 to install the list served on 8444. A valid signed ticket for `event7` must be accepted online with a hub scan line and no gate rejection reason; the six injected-entry checks require `malformed`, `signature_invalid` and `event_mismatch`, respectively, with no hub scan line, both with the hub reachable and unreachable. After the cut, rescanning the used control must give `already_used` and no hub scan line, proving a local decision rather than `hub_rejected`; drill output shows only ticket ids, legacy codes or byte lengths, never whole signed barcodes. Cleanup restores the previous data-centre extra file, waits for the hub and gates to install the restored list, and restores the offline journal and connectivity. Run this drill alone so other scans or list changes do not interfere.

With all four gates running, use `sh lab/north-entrance.sh` (or `MTU=1200 sh lab/north-entrance.sh`). The script sets the north-facing router interface to the selected MTU and prints its ICMP OUTPUT rules as an observation. It prints the fault first, then the precondition: the data centre publishes three newly signed tickets before doors open, and the hub installs them without a restart. Environment checks cover the hub’s served season list and its first 100 generated tickets, the north router interface and MTU, an unused old ticket, three signed new tickets, north1 accepting the old ticket, and gate1 installing the new served list within 90 seconds and accepting `GP-900000000002`. A mismatch, unexpected error, or failed cleanup exits 2. At either MTU, north1 must be online during the old-ticket scan with a matching hub log, install the new list within 90 seconds, and accept the previously unscanned `GP-900000000003`. Failed judgements print `result:` lines in that order and exit 1; success prints `result: north1 ok` and exits 0. The opening scan of `GP-900000000001`, north1’s ticket-fetch lines, hub `/tickets` counters after installation and at the end, and whether the old ticket was admitted offline at 1200 remain observations. Cleanup restores the router MTU, checks OUTPUT is unchanged, restores the previous data-centre extra file and north1 offline journal, waits for the hub to install the restored list, restarts the hub to clear learned path MTU, and restarts north1 after an offline admission. It checks that the hub has seen all four gates again, that each installed the restored list, and that routes to both north gates are restored. Run the drill alone to avoid concurrent scans or list changes.

With the lab running, `sh lab/uplink-failover.sh` finds the primary router's interface by `10.77.30.2/24` and drops INPUT, OUTPUT and both FORWARD directions there. It checks that the interface remains UP, its connected route remains present, and the hub can still ping `10.77.20.2`. A request from `staff-laptop` through the fibre to `10.77.30.10:8080` must time out; using the laptop keeps this check on the cut path even if the hub has already switched. Check 1 requires nonempty data-centre request logs with no source other than `10.77.30.2` or `10.77.30.3`. Check 5 requires both the backup route and its switch log; check 6 requires the latest `dc_link` and `dc_sync` states to be `connected` and `available`, plus a new request from `10.77.30.3` while the cut remains. After removing the cut, check 7 requires the fibre route and those healthy states, plus a return switch log if a backup switch was logged. Missing switches or unavailable service count as failures; failure-state log lines are observations.

Before the cut, check 1 also requires curl status 7 for an API request from `staff-laptop` (`10.77.20.30`), confirming refusal of an unlisted source. The routers' source NAT rules match only the hub, so the laptop keeps its own source address. The data centre team owns the API allowlist.

Run `sh tests/test_uplink_watch.sh` without Docker (also registered with CTest) to check the three-failure and five-success thresholds. `GATEPOST_UPLINK_PROBE` names a replacement ping executable receiving the same marked-ping arguments, `GATEPOST_UPLINK_INTERVAL_MS` sets the interval in non-negative integer milliseconds (default 1000, zero disables waiting), and `GATEPOST_UPLINK_MAX_PROBES` optionally limits the number of checks to a positive integer. Invalid settings log one ERROR line and exit non-zero.

With the lab running, `sh lab/uplink-flap.sh` drops one in four ICMP echo requests from `10.77.20.10` to `10.77.30.10` in the primary router's FORWARD chain, keeps the rule for at least 60 seconds and requires zero uplink changes and a final fibre route; isolated losses do not reach the consecutive-failure threshold.

With the lab running, `sh lab/uplink-reset.sh` opens a connection and receives 304, then sends another request on the same socket after the uplink switch. It requires the old connection to reset and a capture showing the RST came from the data centre. It checks both fibre-to-4G and 4G-to-fibre switches, requiring fresh connections to receive 304 and new data-centre request log entries from the selected exit.

## Provider routing lab

`lab/bgp.yaml` is a separate YAML Compose project, `gatepost-bgp`; the main
`lab/compose.yaml` does not load it. Run `sh lab/keys.sh` so its API stub can
load the data-centre certificate. With `gatepost-venue:local` already built (use
`./scripts/dev.sh build-image`, then `docker compose -f lab/compose.yaml build hub`
if needed), start it from the repository root:

```sh
docker compose -f lab/bgp.yaml up -d
sh lab/bgp/looking-glass.sh fibre 203.0.113.0/24
sh lab/bgp/looking-glass.sh mobile 203.0.113.0/24
sh lab/bgp-paths.sh
docker compose -f lab/bgp.yaml down -v
```

The `hub` at `198.51.100.3` sends curl requests, and `api` at `203.0.113.10`
runs `lab/stub.py` using `/src/lab/data/tickets.gpb` from the venue image. Both are
stand-ins, not Gatepost. This project runs neither the main lab's uplink watcher
nor its API allowlist. `venue-edge` runs no BGP; the drill selects the exit by
removing and restoring its fibre default. Its fibre default has metric 100
and its 4G default metric 400. On the 4G interface it uses SNAT to translate the
venue's `198.51.100.0/29` sources to `192.0.2.130`.

The fibre operator, AS 64496, announces `198.51.100.0/24`; its peer, the 4G
operator AS 64497, announces `192.0.2.128/25`. AS 64498 provides transit to
64497 and the data centre, AS 64500. The data centre announces `203.0.113.0/24`
to both 64496 and 64498. Transit originates no prefix. Customer, peer and provider
routes receive local preference 200, 100 and 50 respectively. Only own and customer
routes may be exported to a peer or provider, so no route crosses from a peer to a
provider or between providers. See the [address plan](NETWORK-PLAN.md#provider-routing-lab)
for ownership of the separate link ranges.

The looking-glass script validates its operator and IPv4 prefix, then prints only
that operator's raw `show ip bgp PREFIX` output. It stands for the operators'
public read-only route query pages. Before printing session information, the drill
polls both looking glasses for up to 60 seconds until each has a best path for
`203.0.113.0/24`. It then reads and prints each router's raw `show bgp summary`,
including received-prefix counts, and runs check 1: every session must be Established
at that point. Next it prints the raw paths and checks that the fibre best AS_PATH
is `64500`; the mobile best must be
`64496 64500`, with `64498 64500` valid but not best. Only these parsed results
permit the shared-AS-64496 conclusion: the access links are separate, but the
normal paths share the fibre operator's backbone. This lab does not change that
dependency or measure BGP convergence time.

For the return-path contrast, the drill drops both directions of the venue fibre
access on AS 64496 while leaving its interface up, then selects the 4G default.
`fibre-access` supplies iptables in the fibre router's network namespace; it is
not another router and does not alter the pinned FRR image. Without SNAT, the
conditional HTTP request must time out with curl status 28, and the fibre access
drop counter must increase: the reply still follows the venue's fixed fibre block.
With SNAT restored and the access still cut, the same request must answer 304 and
the API must record a new request from `192.0.2.130`. Only addresses and counts
are printed from API logs. A cleanup trap removes the cut rules and restores the
fibre default and SNAT, including after an interrupted check; the 4G default stays
installed throughout. The final line counts failures.

The main lab's `backup-router` translating the hub to `10.77.30.3` stands for
what this routing lab shows with `192.0.2.130`.

## DNS

`dnsmasq` at `10.77.20.53` serves venue names and `api.elsworne.example` with a five-second local TTL. Other names are forwarded to Docker's embedded resolver. Run `sh lab/dns-queries.sh` to record local and forwarded answers. Run `sh lab/dns-address-change.sh` to move the API A record from `.30.10` to `.30.11`, reload dnsmasq, and stop the old stub; the script then waits up to 15 seconds for the hub to log `event=dc_link state=connected address=10.77.30.11 previous=10.77.30.10` and fails if it does not. The hub re-resolves after five seconds and on connection failure. Since `getaddrinfo` does not return TTL, the five-second cache setting matches the lab resolver. The hub tries every returned IPv4 address. When a lookup fails it keeps the last good addresses for at most 30 seconds, then logs `event=dc_dns state=failed reason=stale_expired` at `ERROR` and stops using them until a lookup succeeds. Run `sh lab/dns-failure.sh` to exercise this path.

## Mail alerts

The hub learns gate identities from framed `HELLO` messages rather than source IP. If a known gate stops reporting for ten seconds, the hub submits an alert through Mailpit with STARTTLS. Run `sh lab/mail-alert.sh` to stop Gate 1, capture the SMTP exchange and check Mailpit's message API. Mailpit is a local submission and viewing service; the venue manager would read delivered mail through their own mail client.

Run `sh lab/dc-alert.sh` alone to cut the data-centre-facing interfaces on both routers, then restore them and kill the hub's uplink watcher. Each case expects exactly one mail to `manager@elsworne.example` from `alerts@elsworne.example`, with subject `Data centre unreachable` or `Uplink watcher stopped` respectively, through the venue's own mail server, which does not depend on the data-centre link. Like the gate-offline alert, each is sent once after the shared `alert_after_seconds` threshold, with no recovery mail; recovery re-arms it, and `state_file` preserves sent incidents across hub restarts. The watcher writes `/tmp/gatepost-uplink.heartbeat` each loop and [hub.conf](hub.conf) sets `uplink_heartbeat_file` to that path. The watcher takes the path from `GATEPOST_UPLINK_HEARTBEAT` in `compose.yaml`; the two settings must name the same file, or the hub reports `Uplink watcher stopped` one threshold after it starts. The file modification time is its heartbeat because a shell cannot read a portable monotonic clock and both processes share the same wall clock in the hub container; a hub restart gives a new threshold of grace. Submission logs use `event=mail_alert alert=data_centre state=failed/sent` and `alert=uplink_watcher state=failed/sent`; read the dashboard for recovery. The 20-second window allows up to 5 seconds for the data-centre probe (2-second connect timeout plus 3-second pause; the recorded outage took 3.3 seconds to detect), a watcher check every second, the `alert_after_seconds=10` threshold in [hub.conf](hub.conf) shared with the gate-offline alert, a one-second alert loop and 4 seconds for mail submission as in `lab/mail-alert.sh`: 5 + 10 + 1 + 4 = 20. The drill exits 0 if both alerts arrive once, 1 for failed judgements and 2 for an environment mismatch or cleanup failure; cleanup removes its router rules, restarts the hub and checks that the data-centre link and one watcher have returned.

The lab uses [hub.conf](hub.conf). For a deployment, copy [config/hub.conf.example](../config/hub.conf.example) to `/etc/gatepost/hub.conf`, set the SMTP URL, recipient, sender, CA certificate path, and state file path, and point `GATEPOST_HUB_CONFIG` to it if using another location. Set `smtp_user` and `smtp_password_file` for authenticated submission. Put the password in the referenced file with restricted permissions; never put it in the config. The hub atomically writes its alert state to `state_file`; keep that directory persistent and writable. An uncertain SMTP submission reply can cause a retry with the same stable `Message-ID`. SMTP submission cannot provide exactly-once delivery, so the recipient system should de-duplicate by `Message-ID`.

## HTTP ticket distribution

The data-centre stub serves a binary list with `ETag` and byte ranges on plaintext port 8080 and TLS 1.3 port 8443. Both ports use the same source-address allowlist; 8443 also requires the hub's CA-signed device certificate with the `hub01` URI identity. With device TLS configured, the hub syncs from `https://api.elsworne.example:8443/season.txt` using that certificate and verifies the API name; without it, the hub uses HTTP on 8080. The hub resumes a partial transfer using its saved ETag, checks the `Content-Range` start against the part-file length, verifies the full SHA-256 digest against the ETag, and only then renames the file into place. Run `sh lab/http-sync-cut.sh`, `sh lab/http-sync-verify.sh`, and `sh lab/http-sync-chunked.sh` in the venue lab; the cut and chunked drills use TLS.

At startup, the data-centre stub signs and publishes `/season.txt` on both ports as text with `ETag` and byte ranges. The lab-scale list has 20000 tickets in the gates’ signed-list format with key id `season1`; its first 100 tickets match `lab/keys/generated/tickets.txt` line for line. `--season-extra FILE` appends already signed, newline-terminated lines to that generated list. `lab/keys.sh` creates an empty `lab/dc-runtime/season-extra.txt` before the lab starts; drills write their extra tickets there. Only `dc` and `dc2` mount this directory read-only at `/dc-runtime`; the hub and gates do not see it. The stub checks it every 0.5 seconds and republishes a complete list when it changes, rejecting malformed lines while keeping the previous publication. Only `dc` and `dc2` mount the lab signing key. The hub syncs `/season.txt` and serves its verified in-memory list on `/tickets`; `/tickets.gpb` remains available for the `http-sync-*` drills and `hub-sync`.

Without device TLS, the hub's C HTTP listener on port 8081 serves `/status`, `/metrics` and `/tickets`. With device TLS configured, port 8081 serves `/status` and `/metrics` but answers `GET /tickets` with 404; port 8444 serves the list and the other paths over TLS to venue CA-signed gate certificates. `GATEPOST_STATUS_HOSTS` is a comma-separated list of accepted Host values; the default includes the venue name and local loopback addresses. `/tickets` supports `ETag`, `If-None-Match` with 304, and single open-ended byte ranges. Gates fetch the list on startup and every 20 seconds, install it with `fsync` and `rename`, and carry used-ticket state across a reload. Right after the lab starts, the hub may not be answering yet, so a gate's first fetch can time out and log `event=ticket_fetch state=failed`; the next fetch, 20 seconds later, succeeds and logs `state=recovered`. Run `sh lab/http-status.sh` for request validation. The lab's gates use `--hub 10.77.20.10:7000`, so `lab/compose.yaml` adds `10.77.20.10:8081` to the hub's `GATEPOST_STATUS_HOSTS` next to the default names. After the lab starts, run `sh lab/http-sync-install.sh`: it reads the served ETag from gate1 over TLS on port 8444, waits until both gates hold that ETag, and fails if either does not.

The gate logs a `ticket_fetch` failure when fetching starts failing or the reason or phase changes, and logs `state=recovered` after a successful fetch. Read `http` and `curl` alongside the reason:

| `reason` | What to check on call |
| --- | --- |
| `connect` | Check hub DNS, address, listener and network reachability. |
| `timeout` | Check network latency and whether the hub is stalled. |
| `tls_certificate` | Check the hub certificate chain and `hub.venue.lan` name. |
| `tls_handshake` | Check TLS version and handshake errors on both sides. |
| `tls_config` | Check the gate's TLS file paths and certificate setup. |
| `connection` | Check resets and both logs. If the hub rejects the gate certificate, the gate logs `reason=connection curl=56` while the hub logs `status_client state=handshake_failed reason=certificate_untrusted peer=<gate address>`; read them together. |
| `http` | Check the HTTP status and hub ticket endpoint. `http=404` usually means the hub has device TLS and this gate still fetches from 8081. |
| `install` | Check the downloaded list, digest and local write path. |
| `other` | Use the curl code to investigate an unclassified transfer error. |

Read `phase` to locate the failure: `setup` means the gate failed before sending the request; `connect` means no TCP connection was made; `tls` means TCP connected but the TLS handshake did not finish; and `headers` means the connection (and TLS handshake, if used) was up but the response headers did not all arrive. With TLS 1.3, `curl=56 reason=connection phase=headers` can also mean the hub rejected the gate certificate after the handshake; check the hub's `tls_handshake ... reason=` line. `body` means the headers arrived and the body transfer failed; when `received` is below `expected`, it stopped after that many body bytes. `complete` means the download finished, leaving the HTTP status or local installation as the cause. `received` counts body bytes handed to the gate, while `expected` is the Content-Length; `expected=unknown` means no valid Content-Length arrived.

Production builds accept only `https://` and `file://` `GATEPOST_TICKETS_URL` overrides. In test builds with device TLS configured, an `http://` override logs `event=ticket_source state=plaintext reason=url_override` at startup.

## UDP measurement and offline admissions

Run `sh lab/udp-window.sh` to measure stop-and-wait and an eight-packet window under `tc netem` delay and loss. The measured UDP datagrams carry gate IDs and are tracked separately by the hub. Scans and offline reports use the framed TCP gate protocol in the product. Run `bash lab/offline-reports.sh` with the venue lab up: it stops the hub, admits the same ticket at two gates, starts the hub, and checks the duplicate count in `/status`. The `ACCEPT` lines it prints come from each gate's whole container log, so earlier scans in the same lab session are counted too, and there can be more `ACCEPT` lines than reports from this run. `GATEPOST_OFFLINE_FILE` selects the gate's append-only journal; give each gate a persistent writable path. The hub's `GATEPOST_REPORT_FILE` is on the venue lab's persistent bind mount. If the journal is shortened or replaced while the gate runs, the gate logs `offset_reset` and uploads it again from the start; the hub ignores reports it already holds.
