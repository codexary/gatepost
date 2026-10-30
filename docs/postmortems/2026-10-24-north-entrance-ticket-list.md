English | [简体中文](2026-10-24-north-entrance-ticket-list.zh-CN.md)

# 2026-10-24 north entrance ticket list incident: blameless post-mortem

- Date: 2026-10-30
- Participants: Ingrid Larsen (technical lead), Yuki Tanaka (network), Aisha Rahman (security), Noah Williams (drills), Mateo Rossi (gates), Ben Carter (hub), Wang Hao (data centre), Grace Kim (event operations), Fatima Zahra (venue)

## Summary and impact

Before doors opened on Saturday, October 24, the hub was given that day's ticket list and restarted as usual. The north entrance was an event-specific segment behind a link with MTU 1400. Its firewall dropped ICMP destination-unreachable messages, including “fragmentation needed”. The north gates, north1 and north2, stayed online and scanned, but answered `not_in_list` for tickets sold that day; other entrances admitted those tickets. Fatima directed the affected ticket holders to the east entrance and kept the gate logs. Nobody was alerted.

The north gates could connect to the hub, but could not receive the new list body across that link. The measurements below come from lab reproductions after the event; they are not measurements of how long ticket holders waited at the venue or how many were affected.

## Timeline

- 2026-10-24, Saturday before doors-open: The hub received the day's list and restarted. The north gates, north1 and north2, remained online but rejected newly sold tickets as `not_in_list`. Other entrances admitted them. Fatima sent the affected ticket holders east and retained the gate logs; no alert reached anyone.
- 2026-10-26, Monday: Ingrid moved the overdue data-centre alert action from the October 3 review to Ben Carter with Noah Williams, due October 29. Yuki added the north entrance segment to the lab with the entrance firewall as configured on site. Noah reproduced the failure with `lab/north-entrance.sh`: at MTU 1400, it printed `result: north1 new list FAIL (not installed within 90 s; gate1 installed it)` and `result: north1 new ticket FAIL (GP-900000000003 not_in_list)`. At MTU 1200, the handshake failed too, and the drill also printed `result: north1 hub link FAIL (offline during old-ticket scan)`.
- 2026-10-27, Tuesday: Yuki, reviewed by Aisha, changed `lab/compose.yaml` so the router returned “fragmentation needed” to the hub. The unchanged drill then printed `result: north1 ok` at both MTUs. Mateo made failed gate downloads report their phase and progress in `tests/test_ticket_fetch_progress.py`; behind the lab black hole, north1 logged `event=ticket_fetch state=failed http=200 curl=28 reason=timeout phase=body received=0 expected=17706`. Ben showed with `tests/test_ticket_reply_count.py` that an aborted ticket reply was counted as 200.
- 2026-10-28, Wednesday: The hub began counting only completed ticket replies as 200 and the rest as `status="incomplete"`. Mateo and Ben added each gate's installed list version to its heartbeat and a hub comparison with the current list (`tests/test_gate_list_version.py`). Wang and Yuki added Prometheus and Grafana to the venue lab (`lab/monitoring.yaml`). Ben removed an unidentified “unknown” row from gate list status.
- 2026-10-29, Thursday: Noah's `lab/dc-alert.sh` showed that nobody was told when the data centre was unreachable or the uplink watcher stopped. Ben added mail alerts for both, with Yuki supplying the watcher heartbeat. Wang made the data centre publish the signed season list as text; in the lab it held 20000 tickets and was 3,488,890 bytes.
- 2026-10-30, Friday: Noah's `tests/test_hub_season_reload.py`, `tests/test_hub_served_list.py`, and `tests/test_hub_tickets_send_change.py` exposed four failures in the hub as it had run that week: `result: season-only ticket still rejected 10 s after a successful sync (successes=1)`, `result: /tickets served the changed file while the hub decides with the list it loaded`, `result: grown file: sent 1048576 bytes beyond Content-Length 21473706`, and `result: shrunk file: sent 10736690 of 21473706 body bytes and counted the reply as 200`. Ben made the hub decide with and serve one immutable copy of the verified season list. Noah changed drills to deliver list changes through the data centre. His `lab/status-stall-blackhole.sh` then showed a lost north-gate download holding the hub's TLS status port 8444, which then served one connection at a time; a client that stopped reading held it in the same way on a healthy network. Ben changed 8444 to four workers with a queue of 16. The review met that afternoon.

## Cause and detection

Each gate scan and link check opens a TLS connection. The hub's first handshake flight is 1,250 bytes of TLS records (`lab/captures/socket-exchange/tls-connection.txt`) sent as one 1,302-byte IP packet (`lab/captures/socket-exchange/tls-connection.pcap`); its size depends on the certificate chain. That packet fits under MTU 1400, so the gates could appear online and scan. The list body left the hub in 1500-byte packets, which the north link dropped. With “fragmentation needed” filtered by the entrance firewall, the router never told the hub to send smaller packets. The MTU 1200 lab result also lost the handshake, which explains why that reproduction looked like an offline gate rather than a stale list.

The gate logs were the venue evidence; no alert reported the stale list. Before the hub changes on Friday, `/tickets` served the file as it stood on disk while admission decisions used the list loaded at startup. The fetched list and the hub's decision list could therefore differ. That mismatch was a separate finding, not the cause of the north link's packet loss. The lab's incomplete-reply metric and gate list-version status now make stalled delivery and stale installations visible; the data-centre and watcher mail alerts close the overdue alert action from the earlier review.

## Recovery measurements and actions

The router change let the unchanged north entrance drill pass at both MTUs. These are lab results, not a measured venue recovery time. The gate's `phase=body received=0 expected=17706` line distinguished a completed HTTP response header followed by no list body from a failed handshake. Counting aborted replies as `status="incomplete"` and comparing reported installed versions with the current list gave the hub a way to show incomplete delivery and stale gates. The verified season list now supplies both admission decisions and `/tickets` from the same immutable copy, avoiding the separate file-change failures exposed on Friday.

With the 3,488,890-byte season list and the black hole restored in `lab/status-stall-blackhole.sh`, a north gate's lost download held the hub's TLS status port 8444, which then served one connection at a time, for about 6.1 s once per 20 s fetch cycle (`held_ms` 6126 to 6161). A venue gate's `/status` request waited as long; its list fetch timed out after 300 ms. After a new list, venue gates installed it in 18, 38 or 58 s, or took more than 60 s. The roughly 6 s were three 2 s steps: the hub restarted its send deadline before each write, two writes still sent part of their data, and the third sent nothing. A client that stopped reading could hold the port the same way even on a healthy network.

With four workers and a queue of 16 on 8444, the same lab drill's longest `/status` wait was 0.05 s. Each north gate still held one worker for about 6.1 s, but both venue gates installed the new list 18 s after the hub. This limits how a stalled transfer affects other gates; it does not make that transfer complete.

Open actions:

| Action | Owner | Due | Status |
|---|---|---|---|
| Record in ADR 0020 the gate's synchronous list download inside its scan loop and its 300 ms limit. A 3,488,890-byte body needs at least about 93 Mbit/s to arrive within that limit (3,488,890 × 8 / 0.3 s), more with the TLS handshake; a slower link can only keep the old list through 304 replies. Moving the download out of the scan loop remains unscheduled under Mateo Rossi. | Ingrid Larsen and Yuki Tanaka | 2026-10-30 | Open |
| Review port 8081, which is still served by one thread and is for staff only. | Ben Carter | Not scheduled | Open |
| Add jitter to gates' aligned 20 s fetch cycles so they do not all ask together. | Mateo Rossi | Not scheduled | Open |

## What we learned

An online gate and a successful scan connection did not show that a larger ticket list could cross the same path. The firewall's ICMP rule prevented the hub from learning the north link's MTU, while the small handshake concealed the difference. Gate list versions, incomplete-reply accounting and the download-progress log make that gap observable. The later season-list and stalled-client tests also showed that list consistency and a shared status listener matter to admission at other entrances. The lab changes reduce those effects, while the scan-loop download limit, staff port and synchronized fetch cycles remain open.
