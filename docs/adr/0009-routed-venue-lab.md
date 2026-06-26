English | [简体中文](0009-routed-venue-lab.zh-CN.md)

# ADR 0009: Route the venue lab across explicit subnets

- Status: Accepted
- Date: 2026-06-24
- Decision makers: Ingrid Larsen, Yuki Tanaka, Ben Carter, Mateo Rossi; Fatima Zahra owns field validation

## Context

Grace Kim's next venue has its first event on Saturday 2026-07-04. Its gates are on a separate network from the venue server that runs the hub. The earlier two-gate setup connected gates and hub through loopback on one machine, so it could not show the route a scan takes at this venue or distinguish a missing route from an unanswered application request. Fatima needs to know where the gate sends its bytes and what the gate does when the hub does not answer.

## Decision

Use one Compose lab with three networks: `gates` (`10.77.10.0/24`), `venue` (`10.77.20.0/24`), and `datacentre` (`10.77.30.0/24`). One router container has `10.77.10.2`, `10.77.20.2`, and `10.77.30.2`. Compose sets `net.ipv4.ip_forward=1`; the router startup command reads the effective value and sets its `FORWARD` policy to `ACCEPT`.

`gate1` and `gate2` use `10.77.10.11` and `10.77.10.12`. Both route `10.77.20.0/24` via `10.77.10.2`. The hub uses `10.77.20.10:7000` and routes `10.77.10.0/24` and `10.77.30.0/24` via `10.77.20.2`. A data-centre stand-in occupies `10.77.30.10:8080`. The hub sets `GATEPOST_LISTEN_ALL=1` in this lab, binding its listening socket to `0.0.0.0:7000` so it accepts connections on its venue interface. The default outside this lab remains loopback listening.

The gate sends `SCAN gate-id barcode` for known tickets. It also opens a separate short connection for a `STATS` exchange when the main loop sees a new whole second, and uses that result to drive the network light. A scan exchange has a 300 ms deadline shared by connection, sending, and receiving. If the hub cannot provide a valid scan answer, the gate makes a local admission decision and switches off the network light. An answered `STATS` request checks hub responsiveness; it neither admits a ticket nor identifies a gate to the hub.

## Alternatives considered

- Put gates and hub on one Compose network. This is simpler but leaves no explicit gate-to-venue route to inspect.
- Put them on separate networks without a router and reciprocal routes. The lab's intended next hop would then be missing; separate bridges alone do not demonstrate forwarding through the router container.
- Infer scan delivery from a successful `STATS` request. The two exchanges have different payloads and use different short TCP connections.

## Consequences

The lab makes addresses, next hops, TCP packets, and hub replies observable. The two-gate check can establish that the shared hub decides duplicate admission in this routed setup. Offline gates still have separate local admission states and may each admit the same ticket.

This Compose lab does not represent physical switches, VLANs, Wi-Fi, or firewalls. It cannot validate their configuration, coverage, delay, or reliability at the venue. Fatima and the device and network test lab must check the actual field network separately. `STATS` has no `gate-id`; per-gate link accounting at the hub would require a protocol and test change.

## Validation (added 2026-06-26)

The first capture script retained the first gate-to-hub connection on port 7000. In the recorded run its six-byte request was `STATS\n` and its 20-byte answer was `scans=0 tickets=100\n`, so that capture did not establish what happened to the ticket the script submitted. Yuki changed the script to select a gate-to-hub connection whose payload contains `GP-000000000002`; it exits with an error if none is found. It decodes the selected connection inside the gate container with `tcpdump -nn -ttttt -A`, using time relative to that connection's first packet, and records the kernel with `uname -srm`.

The corrected capture contains a 27-byte `SCAN gate1 GP-000000000002\n` request, a seven-byte `ACCEPT\n` reply, the TCP handshake, and FIN from the gate followed by FIN from the hub. The `ss -tnp` snapshots taken afterward show only their header because the short connection has closed. `sh lab/two-gate-scan.sh` checks the gates' outputs and reports `gate1 ACCEPT; gate2 REJECT then ACCEPT`. `./scripts/dev.sh test debug` passed all 16 tests. These are lab results, not field-network measurements.
