English | [简体中文](2026-10-03-data-centre-link-outage.zh-CN.md)

# 2026-10-03 data-centre link outage: blameless post-mortem

- Date: 2026-10-09
- Participants: Wang Hao (data centre), Yuki Tanaka (network), Ben Carter (hub), Noah Williams (drills), Grace Kim (operator contracts), Ingrid Larsen (technical lead), Fatima Zahra (venue)

## Summary and impact

After doors-open on Saturday, October 3, equipment in the fibre operator's network beyond the venue router failed for about forty minutes. The router's link and next hop stayed up. The hub logged `event=dc_link state=failed`, then later `event=dc_sync state=failed`. When the operator repaired the fault, the hub recovered by itself, logging `event=dc_link state=connected` and `event=dc_sync state=available`.

Gates continued admitting normally with the hub's own list. Admission was unaffected, nobody at the venue noticed, and nobody was alerted. Synchronization stopped and the hub's data-centre copy went stale. The planned move to deciding admission with that synchronized list will make this dependency affect entry; it is not connected today. The roughly forty minutes describe the venue incident, not a lab measurement.

## Timeline

- 2026-10-03, Saturday after doors-open: The fibre path failed beyond the venue router for about forty minutes. The hub logged connection failure and later synchronization failure; both recovered after the operator's repair. Venue admission continued normally, without an alert.
- 2026-10-05, Monday: Wang Hao found the gap in venue synchronization requests in the data centre's access records. Yuki matched the interval to the hub's logs. Knowing only that the hub could not reach the data centre, she added `backup-router`, NAT and inbound connection restrictions on both routers, startup health checks, and a watcher that switched when the next hop stopped answering. Grace required an exit independent of the fibre operator.
- 2026-10-06, Tuesday: The operator's fault note identified equipment beyond the venue router, whose link and next hop had stayed up. Noah reproduced that condition in `lab/uplink-failover.sh`; the next-hop watcher never switched. Monday's change would not have helped this incident.
- 2026-10-07, Wednesday: Wang limited the API to the two exit addresses and checked rejection of other sources. Yuki changed the watcher to marked ICMP checks reaching the data centre through the fibre, including while ordinary traffic used 4G.
- 2026-10-08, Thursday: Noah added the failing unit test and a drill losing one check in four. Yuki required three consecutive failures to switch and five consecutive successes to return. Noah checked that existing connections reset in both directions while new connections work. Ingrid and Yuki accepted ADR 0017.
- 2026-10-09, Friday: Yuki's provider looking-glass checks showed a shared backbone. The ADR addendum records the unmet independence requirement and follow-up. The team completed this review with the lack of alerting still open.

## Cause and detection

The failed equipment was beyond the device that the venue could still reach. An interface being UP and a gateway answering did not establish reachability to the data centre. The Tuesday drill drops traffic at the primary router's data-centre-facing interface without taking it down: its connected route remains, the next hop answers, and the API cannot be reached. The backup router is unaffected, but the original watcher has no failed check to act on.

Discovery depended on Wang's Monday review of access records, not an alert. The hub already recorded the failure; those events did not notify anyone. The hub's mail alert in `gate-hub/alert.c`, enabled with `GATEPOST_ALERTS`, only sends “Gate … offline” when a configured gate has not been seen for the number of seconds set by `alert_after_seconds` in the hub configuration; it does not monitor the data centre. The exposed data-centre sync counter `gatepost_dc_sync_attempts_total{outcome="error"}` (`docs/operations/metrics.md`) was rising, but no alerting rule watches it. There is no individual fault to assign: Yuki's Monday change used the information available before the operator's note, and normal admission gave venue staff no visible symptom. The checks and notification coverage need to match the dependency being protected.

## Recovery measurements and actions

The venue's roughly forty-minute outage ended with the operator's repair. Separately, with the next-hop watcher, the lab records `event=dc_link state=failed` at 3.3 seconds and `event=dc_sync state=failed` at 68.4 seconds from the cut. The latter delay follows the code: the synchronization loop may first wait up to twenty seconds; `hub_sync_once` then makes five attempts, each with an eight-second timeout and a two-second pause after failure, including the fifth. When all five attempts time out, that is fifty seconds of attempts and pauses, or fifty to seventy seconds from the cut. This explains the measurement's scale; it does not replace the recorded value.

With hysteresis, the cut-to-`event=uplink state=4g` interval is 3.4 seconds. All data-centre traffic is lost until that switch. Removal-to-`event=uplink state=fibre` is 4.4 seconds. With one check in four lost, the single-check watcher makes 30 switches in 60 seconds. These are separate lab measurements, not the venue outage duration or a recovery guarantee. The hub's two-second connection timeout and three-second pause between connection-check rounds also mean `dc_link` events need not coincide with route changes.

The changes provide the 4G router, NAT on both exits, a rule preventing the data centre from opening connections to the hub, startup checks for installed NAT and allowlist rules, marked checks through the fibre, and consecutive-failure/success thresholds. The data-centre team owns the two-address allowlist. `lab/uplink-reset.sh` checks the reset of an old connection and success of a new one after switching in each direction. Clients must reconnect. An exited watcher leaves the route unchanged, writes one ERROR line and performs no further switches.

Open actions:

| Action | Owner | Due | Status |
|---|---|---|---|
| Address the lack of an alert when the data centre is unreachable, including when the uplink watcher has exited; notifications must reach people through a path that does not depend solely on the failed link. On 2026-10-26, after the due date passed, Ingrid reassigned this from Yuki Tanaka to Ben Carter; Yuki remains responsible for making the uplink watcher report that it is alive. The mail alerts are implemented in [gate-hub/alert.c](../../gate-hub/alert.c) and described under [Operating it](../../README.md#operating-it); the [drill](../../lab/dc-alert.sh) and [test](../../tests/test_dc_alerts.py) cover them, and the [uplink watcher](../../lab/uplink-watch.sh) supplies the heartbeat. | Ben Carter with Noah Williams | 2026-10-29 | Done (2026-10-29) |
| Ask the 4G operator for a path to the data centre without AS 64496, or find another operator; review before the next season's contract renewal. Yuki supplies the looking-glass results; consult Wang because the data centre also connects to 64496. | Grace Kim | 2026-11-30 | Open |
| Resolve the gap between ICMP and the hub's `dc_probe`: ICMP can answer while the API is down and nothing switches. | Ben Carter | Not scheduled | Open |

The shared-backbone finding remains unresolved. In the provider routing lab, the fibre looking glass shows `64500`; 4G prefers `64496 64500` over the valid `64498 64500` alternative because peer routes outrank provider routes. Both exits therefore use the fibre operator's AS 64496. Access links are independent, the backbone is not, so Grace's Monday requirement is not met. This lab uses documentation addresses and AS numbers, with stand-ins for the hub and API. Details and the follow-up are in [ADR 0017](../adr/0017-add-a-backup-exit.md).

## What we learned

A reachable gateway is not evidence that the service beyond it is reachable. A second access link does not establish an independent path through the operators. Logs without notification left a forty-minute outage unnoticed; successful admission concealed a failed dependency that will matter more once the synchronized list drives admission. Recovery checks must cover the route, fresh service requests, old connections and the watcher itself, while the open actions remain visible.
