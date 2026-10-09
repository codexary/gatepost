English | [简体中文](0017-add-a-backup-exit.zh-CN.md)

# ADR 0017: Add a 4G backup exit for the hub's data-centre traffic

- Status: Accepted
- Date: 2026-10-08
- Decision makers: Ingrid Larsen, Yuki Tanaka
- Consulted: Wang Hao (data-centre allowlist), Noah Williams (drills)

## Context

After doors-open on 2026-10-03, the fibre operator's equipment beyond the venue router failed for about forty minutes. The router's link and next hop stayed up. Gates continued admitting with the hub's own list; admission was unaffected and nobody at the venue noticed. The hub logged a failed data-centre connection and later failed synchronization, but nobody was alerted. Both recovered when the operator repaired the fault.

On Monday, October 5, Wang Hao found the gap in the data centre's access records and asked Yuki Tanaka, who matched it to the hub's logs. Yuki then knew that the hub could not reach the data centre, but not where the fault lay. She added a 4G exit and a next-hop check. Grace Kim required a backup that did not depend on the same operator. Tuesday's operator fault note placed the failure beyond the venue router; Noah's drill reproduced an interface and next hop that stayed up while the data centre was unreachable.

The hub's synchronized copy goes stale during a cut. Using that copy for admission is already planned as follow-up to the synchronization work; once that is connected, the same outage would affect admission. We are adding a backup now rather than waiting for that dependency to become live.

## Decision

1. Add `backup-router` for the 4G exit. The hub's route to `10.77.30.0/24` prefers `router` at `10.77.20.2` with metric 100; the backup at `10.77.20.3` has metric 400. In the lab both routers attach directly to the data-centre network; real 4G reaches it over the internet.
2. Both routers apply `MASQUERADE` to traffic from hub `10.77.20.10/32` toward `10.77.30.0/24`, and drop forwarded `NEW` connections from that network to the hub. The data centre cannot open connections to the hub. Each router's health check verifies its NAT rule; the hub waits for `condition: service_healthy` so its first request cannot escape before NAT is installed.
3. `lab/uplink-watch.sh` sends an ICMP check to `10.77.30.10` every second. Mark `0x30` selects table 130 through the fibre, even while ordinary traffic uses 4G. After three consecutive failures it removes the preferred route and logs `event=uplink state=4g`; after five consecutive successes it restores that route and logs `event=uplink state=fibre`.
4. The data-centre team owns the API allowlist. Wang Hao admits the two exit addresses, `10.77.30.2` and `10.77.30.3` in the lab, and rejects other sources at TCP port 8080 on `dc` and `dc2`. The hub also waits for their allowlist health checks. The drill checks requests from startup onward and rejection of an unlisted source.

## Options considered

- Ping the gateway: Monday's watcher checked `10.77.20.2`. In Tuesday's `lab/uplink-failover.sh`, the primary interface remained UP, its connected route remained present, and the next hop answered while the data centre was unreachable. The watcher never switched; gateway reachability cannot detect this fault.
- Switch after one lost ICMP reply: `lab/uplink-flap.sh` loses one check in four. The single-check watcher makes 30 switches in 60 seconds. Consecutive failures and successes avoid switching back and forth on isolated loss.
- Check the API instead of ICMP: this would test service behaviour more directly. It is not selected for this change; the watcher remains a lab script, and the hub's existing connection check is unchanged. The gap is explicit below.

## Consequences

The thresholds trade fewer unnecessary switches for a period of lost traffic. In the hysteresis drill, the interval from the cut to the `event=uplink state=4g` line is 3.4 seconds; all data-centre traffic is lost during that interval. From removal of the cut to `event=uplink state=fibre` is 4.4 seconds. These lab intervals are separate from Saturday's roughly forty-minute venue outage and are not recovery guarantees. Higher thresholds extend the loss window. A delayed `dc_link` failure can still appear after a switch: `dc_probe` allows two seconds for a connection attempt made during the cut, then waits three seconds between rounds. Its log timing is not the route-switch time.

Three known limits remain:

1. The ICMP watcher and the hub's `dc_probe` are not connected. `dc_probe` opens and closes a TCP connection each round; it does not check an HTTP response. ICMP can answer while the API is down, and then nothing switches.
2. If the watcher exits on an error, it writes one `level=ERROR event=uplink state=error` line. The hub stays on its current route; the watcher is not restarted and no further automatic switches occur.
3. Connections opened through one exit are reset after a switch in either direction. The other router has a different source translation, so the data centre does not recognize the old connection's next packet. `lab/uplink-reset.sh` checks the reset and a successful new connection for both fibre-to-4G and 4G-to-fibre changes. Clients must reconnect.

## Addendum (2026-10-09): both exits share the fibre operator's backbone

Yuki checked the operators' looking glasses for the data-centre prefix `203.0.113.0/24`. The fibre operator, AS 64496, shows AS_PATH `64500`, its data-centre customer. The 4G operator, AS 64497, selects `64496 64500`. Its alternative `64498 64500` is valid but not selected: the peer route has local preference 100, above the provider route's 50. Both exits therefore reach the data centre through the fibre operator's backbone, even though 64496 does not appear in its own looking glass's AS_PATH.

Grace's Monday requirement is not met. The access links are independent, but the backbone is not. The backup can bypass the failed fibre access segment; it does not remove dependence on AS 64496. This remains an open risk and is not resolved by this change.

Grace Kim will ask the 4G operator whether it can reach the data centre without AS 64496, for example through its upstream AS 64498, or find another operator with such a path. Yuki supplies the looking-glass results. Review before the next season's contract renewal, by 2026-11-30. Wang Hao is consulted because the data centre also connects to AS 64496.

The separate provider routing lab (`lab/bgp.yaml`, `lab/bgp-paths.sh`) uses documentation addresses from `192.0.2.0/24`, `198.51.100.0/24` and `203.0.113.0/24`, and documentation AS numbers in 64496–64511. Its hub and API are stand-ins, not the Gatepost processes; `lab/bgp/looking-glass.sh` represents the operators' read-only query pages. The venue edge uses static routes, not BGP. Its 4G SNAT address, `192.0.2.130`, lets replies return through the mobile operator instead of the failed fibre access link. That fixes the return path's access dependency, not the shared-backbone risk.
