English | [简体中文](0016-segment-venue-addresses.zh-CN.md)

# ADR 0016: Segment venue addresses and reserve gate leases

- Status: Accepted
- Date: 2026-09-24
- Decision makers: Ingrid Larsen, Yuki Tanaka, Mateo Rossi; Noah Williams for lab validation; Fatima Zahra for venue access

## Context

At doors-open on 2026-09-19, a venue technician connected a laptop to a spare gates-segment port beside lane 1 to try a spare reader, then manually entered `10.77.10.11` from the printed address sheet. That line belonged to gate1. After the laptop announced the address, the hub's ARP entry for `.11` moved to the laptop's MAC. Gate1 logged a hub timeout and failed ticket refresh and admitted offline for about twelve minutes; gate2 was unaffected. Gate1 reconnected within a minute after the laptop was unplugged. There is no count of failed admissions from that day.

On 2026-09-21, Fatima gave Yuki gate1's logs and the observation about the laptop; the hub had no gate1 scans in that interval. Yuki found that the hub also had a gates interface at `10.77.10.10`, added in August for the UDP measurement. Its connected `10.77.10.0/24` route existed before the start command tried to add an equal-prefix, equal-metric route via `10.77.20.2`; that command failed with `RTNETLINK answers: File exists`. The semicolon-separated command continued to start the hub. Gate1's request therefore passed through the router, while the hub's reply left directly through its gates interface. The hub's neighbour entry decided the reply's destination MAC.

## Decision

1. Gates use DHCP leases reserved by MAC: gate1 `02:5e:7a:31:c4:01` receives `10.77.10.11`, gate2 `02:5e:7a:31:c4:02` receives `.12`. The dynamic pool is `.100`–`.120`, separate from Docker's `.128/25` automatic range.
2. Staff devices remain on `10.77.20.0/24`; spare gates-segment ports are not for them. Fatima works with the venue to put the switch configuration in place, such as disabling unused ports or allowing only registered devices. The lab does not model or validate this switch control.
3. Vendors and visitors use `10.77.40.0/27`, with router `10.77.40.2` as their gateway. The router drops forwarded traffic from this segment to the venue's `10.77.0.0/16`, including gates, staff, and data-centre segments.
4. The hub connects only to `10.77.20.0/24`. Gate–hub traffic passes through the router in both directions. Its start command uses `set -e` so a failed route command stops startup. `lab/udp-window.sh` sends to `10.77.20.10`. `udp_scan` drops its `DISCOVER` listener: no gate sent `DISCOVER`, and broadcasts on the gates segment cannot reach the hub after it leaves that segment.
5. Gated logs `event=address_conflict` when an ARP received on its interface gives the gate's IPv4 address as sender with another MAC. It does not defend the address. On a switched link it can observe broadcasts such as the laptop's announcement and its broadcast gateway requests, for example the first request or one after a neighbour entry fails. Without `-b`, `arping` switches to unicast after the first reply, and hosts mostly use unicast probes to refresh a gateway entry; gate1 cannot see those packets. It detects a conflict when a broadcast arrives, not continuously. The packet socket needs the additional `CAP_NET_RAW`; granting this capability is justified by the diagnostic evidence it provides when a gate times out. The deployment unit grants only this capability.

## Options considered

- DHCP reservations alone stabilize compliant clients but cannot stop a manually entered address.
- Router filtering alone cannot stop a device already on gate1's local segment.
- Keeping the hub's gates interface lets devices on that segment reach it without the router. The router then sees only one direction of gate–hub traffic, which could break future stateful filtering.
- Having gate1 defend the address would make neighbour entries flap while the other device continues answering; it could also harm the rightful holder if gate1 is misconfigured.
- Reducing the hub's or router's reachable time changes ARP behaviour for the whole machine and does not enforce access boundaries.

## Consequences

After a conflicting device leaves, recovery waits for the neighbour entry on the device sending the last hop of the reply. After this change, that is the router. In six lab runs with a laptop asking for its gateway every five seconds, gate1 reconnected 4.0–14.6 seconds after unplugging: three corrections followed gate1's own gateway ARP, and three followed failed unicast probes and a router broadcast. Friday's drill was a separate run: the router's entry returned 14.6 seconds after unplugging, and gate1 came online on its next scan at 14.7 seconds. While the laptop remained, five runs had brief restorations lasting 2.4–4.5 seconds from reconnection before another laptop ARP took the entry. In six quieter runs with a single announcement, gate1 recovered 24.7–37.1 seconds after going offline while the laptop was still present, through its own gateway ARP. These are lab measurements, not a recovery guarantee; recovery may take longer when neither side is due to probe. A reservation cannot prevent a manually configured conflict.

## Validation (added 2026-09-25)

`lab/venue-network.sh` checks reserved leases, gateway ARP, the two hops to the hub, TTL exceeded and port-unreachable ICMP, the guest rule, and the four probes counted by it. `lab/address-conflict.sh` checks the neighbour entry, gate1 offline state, conflict log, and recovery after the laptop is removed without flushing caches. In the Friday recording, the router's entry returned to gate1 14.6 seconds after unplugging and gate1 was online on its next scan at 14.7 seconds; all five checks passed.
