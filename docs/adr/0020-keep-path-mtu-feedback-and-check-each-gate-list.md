English | [简体中文](0020-keep-path-mtu-feedback-and-check-each-gate-list.zh-CN.md)

# ADR 0020: Keep path-MTU feedback and check each gate's ticket list

- Status: Accepted
- Date: 2026-10-30
- Decision makers: Ingrid Larsen, Yuki Tanaka, Ben Carter
- Consulted: Aisha Rahman (security review of the router change), Mateo Rossi (gate list version and download log), Noah Williams (drills), Wang Hao (season list), Fatima Zahra (venue)

## Context

[ADR 0019](0019-authenticate-devices-with-mutual-tls.md) put ticket lists on the mutual-TLS status port. The [north entrance review](../postmortems/2026-10-24-north-entrance-ticket-list.md) records the incident and lab measurements: an online gate could scan while the larger new list could not cross its path. On Monday, October 26, `feat(lab): add the north entrance segment` and `test(lab): show north gates keep their old list behind a path-MTU black hole` made that gap reproducible.

On Tuesday, October 27, `fix(lab): let the venue router return fragmentation-needed to the hub` restored path-MTU feedback; `fix(gated): log the phase and bytes of a failed list download` and `test(gate-hub): show an aborted ticket reply is counted as 200` exposed gaps in diagnosis. On Wednesday, October 28, `fix(gate-hub): count only completed ticket replies` and `feat(gated,gate-hub): report each gate's installed list version in its heartbeat` made delivery and each gate's installed version visible.

On Thursday, October 29, `feat(lab): publish the season list as signed text` supplied the larger list used in the drills. On Friday, October 30, `test(gate-hub): show a ticket only in the synced season list is rejected` and `fix(gate-hub): decide with and serve the verified season list` aligned admission with the served list; `test(lab): show a north gate behind a path-MTU black hole holds the TLS status port`, `test(gate-hub): show one stalled client holds the TLS status port for every gate`, and `fix(gate-hub): serve the TLS status port from four workers` addressed the shared listener. Ingrid, Yuki and Ben accepted this decision.

## Decision

1. Venue routers return ICMP “fragmentation needed” (type 3 code 4) to senders and continue dropping other destination-unreachable messages. Record the MTU of each routed segment in the network plan.
2. Each gate reports the version (ETag) of its installed list and when it last confirmed that list in its heartbeat. The hub shows and exports each gate as `current`, `stale` or `unknown`; no reported version means `unknown`, not an error.
3. Count a `/tickets` reply as 200 only after it has been sent completely; otherwise count `status="incomplete"`. A failed gate download logs its phase and bytes received.
4. Decide with and serve the same verified season list: its SHA-256 must equal its ETag, the whole list must load under the start-file rules, and the file and its directory must be synced. Keep a refused list out and try it again next round. The hub still leaves ticket-signature checks to gates, as in ADR 0018 and [ADR 0019](0019-authenticate-devices-with-mutual-tls.md), limit 6.
5. Serve port 8444 with four workers and a queue of 16. Close connections arriving beyond a full queue and count them in `gatepost_status_queue_full_total{listener="status"}`. Port 8081 remains one thread for staff. Deadlines remain 2 s per step and 10 s per connection.

## Options considered

- Clamp TCP MSS on the north link: this hides the path's real MTU and must be maintained on every path. Not chosen.
- Lower the hub or gate MTU: this changes every path to fix one. Not chosen.
- Judge a gate's list by file age: age keeps growing through 304 replies and does not say whether the list is newest. Comparing versions was chosen.
- Shorten the 8444 deadline for list replies or add jitter to gate fetch cycles: a shorter deadline ties the hub to the gates' 300 ms limit; jitter does not shorten a hold. Workers were chosen, while jitter remains an open action in the review.

## Consequences and known limits

1. Small replies can hide an interruption. The hub hands a reply to the kernel and counts it complete when every write returns. In the venue lab (Linux `7.0.14-linuxkit`, `net.ipv4.tcp_wmem` `4096 16384 4194304`), a gate that took nothing after its request and acknowledged nothing still had 30,750 bytes accepted by the kernel in 5 of 5 runs: 24,984 bytes at once and 5,766 more after the first 2 s step. `ss` showed `Send-Q` 30,750 and send buffer `tb46080`. Those bytes were a 342-byte header, three 8214-byte records and 5,766 bytes. Each 8214-byte record carries 8192 bytes of list, so the accepted data includes about 30 KB of list, roughly 175 to 180 lines of 170 to 174 characters. A list that small can be handed over whole and counted as 200 even when the gate has gone. The lab season list is much larger, about 3.5 MB (3,488,890 bytes), so `status="incomplete"` is meaningful for it. The threshold depends on the kernel and its settings.
2. `CONFIG` carries no MAC. The hub accepts the list version a gate reports. Anyone holding that gate's certificate and key can report a false list status for it; see [ADR 0019](0019-authenticate-devices-with-mutual-tls.md), limits 3 and 4.
3. A gate downloads its list synchronously in its scan loop with a 300 ms limit. Receiving the whole 3,488,890-byte list needs at least about 93 Mbit/s (3,488,890 × 8 / 0.3 s), more with the TLS handshake. On a slower link, a gate can only keep its old list through 304 replies. Moving the download out of the scan loop is Mateo Rossi's open action, not scheduled.
4. A stuck connection still holds one 8444 worker for up to 10 s; 4 to 6 s was measured for a client that stopped reading or lost power after its request. Four such connections make others wait, and a holder of gate certificates can do this deliberately. Port 8081 still has one thread.
5. Gates fetch on aligned 20 s cycles without jitter.
6. The router passes only type 3 code 4. A path elsewhere that drops it is again a black hole. Gate list status and the incomplete count reveal such a path; they do not repair it.
7. The hub decides with the verified season list but still does not check ticket signatures; the limit in ADR 0018 and [ADR 0019](0019-authenticate-devices-with-mutual-tls.md), limit 6, is unchanged. This ADR does not supersede any part of ADR 0019.
