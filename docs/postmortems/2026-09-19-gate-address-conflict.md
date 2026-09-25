English | [简体中文](2026-09-19-gate-address-conflict.zh-CN.md)

# 2026-09-19 gate1 address conflict: blameless post-mortem

- Date: 2026-09-25
- Participants: Fatima Zahra (venue), Yuki Tanaka (network), Noah Williams (device and network lab), Mateo Rossi (gate software), Ingrid Larsen (technical lead)

## Summary and impact

At doors-open on September 19, a venue technician connected a laptop to a spare gates-segment port beside lane 1 to try a spare reader, and manually entered `10.77.10.11` from the printed address sheet. That line belonged to gate1. After the laptop announced the address, the hub's ARP entry for `.11` changed to the laptop's MAC. Gate1 logged `event=hub_link state=offline reason=timeout` and `event=ticket_fetch state=failed` and admitted offline for about twelve minutes; gate2 was unaffected. Gate1 reconnected within a minute of the laptop being unplugged. Its offline admissions reached the hub through the existing reports. There is no verified count of failed scans from the day.

## Timeline

- 2026-09-19, Saturday doors-open: The laptop joined the gates segment, took gate1's `.11` manually, and announced it. The hub's neighbour entry moved to the laptop; gate1 timed out and admitted offline. The laptop was unplugged after about twelve minutes, and gate1 reconnected within a minute.
- 2026-09-21, Monday: Fatima gave Yuki gate1's logs and noted the laptop; the hub had no gate1 scans for that interval. Yuki found the hub's gates interface and connected route, its failed route command through the router, and the semicolon-separated start command that continued after the failure.
- 2026-09-22, Tuesday: Noah reproduced the problem on the gate1–hub path. Four drill checks passed, covering the changed entry, offline gate, and recovery; the missing conflict-log check failed.
- 2026-09-23, Wednesday: Mateo made gated log a broadcast ARP in which another MAC claimed its IP, without defending the address. Yuki removed the hub's gates interface, restored the symmetric path through the router, made failed route commands stop startup, and arranged reserved DHCP leases and separate staff and guest segments.
- 2026-09-24, Thursday: Noah added the venue network capture checks; ADR 0016 was accepted.
- 2026-09-25, Friday: Noah recorded network captures and the conflict drill, and the team completed this post-mortem.

## Cause and detection

Two interfaces on one link claimed `.11`. ARP does not validate DHCP leases; receivers can update neighbour entries from received ARP. The hub's second gates interface had been added in August for the UDP measurement, giving it a connected route to `10.77.10.0/24`. Adding the equal-prefix, equal-metric route via `10.77.20.2` then failed with `RTNETLINK answers: File exists`; the semicolon-separated start command continued. A gate1 request reached the hub through the router, while the reply left the hub's gates interface according to the hub's neighbour entry. After the laptop's announcement, that entry named its MAC. Gate1's timeout alone could not distinguish an address conflict from routing or service failure.

No individual action is the root cause. Trying a spare reader and using the printed sheet are foreseeable venue tasks. A spare port allowed a non-gate device onto the gates link, while gated lacked an explicit conflict log. The hub's second interface also bypassed the intended return path, and its startup error did not stop service.

## Recovery measurements and actions

The roughly twelve-minute offline period and reconnection within a minute are observations from the venue day. Separately, in twelve pre-fix lab runs, the hub's entry returned to gate1 3.9–41.8 seconds after unplugging; gate1 came online on its next scan. After the fix, the router owned that entry. In six lab runs with continuing laptop ARP, gate1 reconnected 4.0–14.6 seconds after unplugging. Friday's drill was a separate run: the router entry returned 14.6 seconds after unplugging and gate1 came online on its next scan at 14.7 seconds. While the laptop stayed, five runs had brief restorations lasting 2.4–4.5 seconds from reconnection. In six separate runs with one announcement and then silence, gate1 recovered 24.7–37.1 seconds after going offline while the laptop remained, when its own gateway ARP corrected the router's entry. These lab figures are not a venue recovery guarantee; it may take longer when neither side is due to probe.

The hub now stays on the staff segment so both directions pass through the router; failed route commands stop startup. Gates obtain MAC-reserved DHCP leases; gated logs observed conflict broadcasts. Staff, vendors, and visitors use their assigned segments, and the router drops guest traffic toward internal venue networks. The venue switch must restrict access to spare gates-segment ports. The lab neither models nor validates that switch configuration. DHCP reservations cannot prevent a manually entered duplicate address.

## What we learned

When gate1 goes offline, compare its log with the neighbour entry on the device sending the last hop of the reply. A conflict log warrants checking which device joined the local link. Without conflict evidence, check the lease, next hop, route, and service port. The changes address access boundaries and diagnostic visibility without blaming the person who connected the laptop.
