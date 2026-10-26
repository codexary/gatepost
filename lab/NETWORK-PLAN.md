English | [简体中文](NETWORK-PLAN.zh-CN.md)

# Venue network plan

| Segment / Docker network | Prefix | Router address | Devices | Who belongs there |
| --- | --- | --- | --- | --- |
| Gates / `gates` | `10.77.10.0/24` | `10.77.10.2` | DHCP `10.77.10.53`; gate1 `10.77.10.11`; gate2 `10.77.10.12` | Only gates, with their router and DHCP service |
| North entrance / `north` | `10.77.11.0/24` | `10.77.11.2` | north1 `10.77.11.11`; north2 `10.77.11.12` | North entrance gates and their router |
| Staff / `venue` | `10.77.20.0/24` | router `10.77.20.2`; backup-router `10.77.20.3` | hub `10.77.20.10`; staff-laptop `10.77.20.30`; DNS `10.77.20.53`; mail `10.77.20.25` | Staff devices and the hub, with venue services |
| Data centre / `datacentre` | `10.77.30.0/24` | router `10.77.30.2`; backup-router `10.77.30.3` | dc `10.77.30.10`; dc2 `10.77.30.11` | Data-centre services |
| Guest / `guest` | `10.77.40.0/27` | `10.77.40.2` | guest-phone `10.77.40.10` | Vendors' and visitors' devices |

```mermaid
flowchart LR
  gates["Gates / gates"] <--> router[Router]
  north["North entrance / north"] <--> router
  staff["Staff / venue"] <--> router
  router <--> dc["Data centre / datacentre"]
  router <--> guest["Guest / guest"]
  staff <--> backup["backup-router / 4G"] <--> dc
```

The router forwards between the five segments and drops everything from the guest segment to the venue's own `10.77.0.0/16` networks; the guest phone's only gateway is the router, and the hub reaches the guest prefix through the router too, so a reply could only come back through the router and a missing reply means that rule dropped the packet. The hub is connected only to the staff segment, so traffic between gates and the hub passes through the router in both directions. Gates talk to their gateway and, through it, to the hub; they do not talk to each other. The diagram only shows which segments connect to the router; the rule above still drops guest traffic to every venue network.

Gates receive reserved DHCP leases by MAC: gate1 (`02:5e:7a:31:c4:01`) gets `10.77.10.11`, and gate2 (`02:5e:7a:31:c4:02`) gets `10.77.10.12`. The dynamic pool `10.77.10.100`–`10.77.10.120` and Docker's own `10.77.10.128/25` allocation range stay apart from these reservations and from each other. A reservation cannot stop a device from entering an address by hand. The venue's switch configuration therefore keeps other devices off the gates segment; this switch configuration is not modelled in the lab. The gate daemon also logs `event=address_conflict` when it detects another MAC using its address.

## North entrance addressing

The north entrance has no DHCP relay, so north1 and north2 set their addresses statically in their containers. Their MAC addresses are `02:5e:7a:31:c4:11` and `02:5e:7a:31:c4:12`, respectively. Docker allocates other addresses from `10.77.11.128/25`, away from the gates. The hub reaches this segment through the venue router at `10.77.20.2`.

The segment was set up as on site, with the venue's entrance firewall settings copied onto the router. The router's OUTPUT chain allows ICMP fragmentation-needed messages before dropping other destination-unreachable messages:

```sh
iptables -A OUTPUT -p icmp --icmp-type fragmentation-needed -j ACCEPT
iptables -A OUTPUT -p icmp --icmp-type destination-unreachable -j DROP
```

Path-MTU discovery depends on fragmentation-needed: only this message tells a host that a link along the path has a smaller MTU. The router still sends no other destination-unreachable messages.

## Data-centre exits

The fibre exit is `router`; `backup-router` provides the 4G exit. In the lab both routers attach directly to the data-centre network; a real 4G link reaches the data centre across the internet.

The hub has two routes to `10.77.30.0/24`: `via 10.77.20.2 metric 100` and `via 10.77.20.3 metric 400`. `lab/uplink-watch.sh` runs `ping -m 48 -c 1 -W 1 10.77.30.10` on a one-second cycle by default, checking ICMP replies from the data-centre address, not TCP port 8080 or API availability. Mark 48 is `0x30`; a policy rule at priority 130 sends packets with that mark to table 130, whose `10.77.30.0/24 via 10.77.20.2` route keeps the check on the fibre even while ordinary traffic uses 4G. The script installs this route and rule idempotently at startup. By default, three consecutive unanswered pings remove the metric-100 route, and five consecutive replies restore it; an opposite result resets the streak. `GATEPOST_UPLINK_FAILURES` and `GATEPOST_UPLINK_SUCCESSES` accept positive integers to change these thresholds. Startup logs record the thresholds and interval actually used, and switch logs carry `failures` or `successes`. The metric-400 route stays installed.

Ping status 1 means no reply; any other non-zero status is a command error, not a lost reply. If the watcher exits on a startup or runtime error, it logs one ERROR line and exits non-zero. The hub keeps running on whichever data-centre route was installed; the watcher does not restore a route on exit, and no further automatic switching occurs.

Both routers enable IPv4 forwarding, set `iptables -P FORWARD ACCEPT`, and install these rules:

```sh
iptables -t nat -A POSTROUTING -s 10.77.20.10/32 -d 10.77.30.0/24 -j MASQUERADE
iptables -A FORWARD -s 10.77.30.0/24 -d 10.77.20.10/32 -m conntrack --ctstate NEW -j DROP
```

Source NAT makes the data centre see the selected exit's `10.77.30.2` or `10.77.30.3` address and sends replies back through that exit. The NEW rule prevents the data centre from opening connections to the hub while allowing replies to hub-initiated connections. The primary router also keeps its guest drop rule and the entrance firewall rule described under North entrance addressing. Each router's healthcheck checks for the exact MASQUERADE rule every second; the hub waits for both routers to be healthy so it cannot reach the data centre before NAT hides its private address.

The data centre team owns the API allowlist: `dc` and `dc2` accept TCP ports 8080 and 8443 only from `10.77.30.2` and `10.77.30.3`, reject other sources with a TCP reset, and must pass their firewall and listener healthchecks before the hub starts. Port 8443 also requires the hub's client certificate naming `urn:elsworne:gatepost:hub:hub01`. These rules do not restrict ICMP.

A TCP connection opened through one exit does not migrate to the other. Each router keeps its own NAT mappings; after a switch, the next packet on the old connection is translated to a different source address by the new exit, so the data centre has no matching connection and returns a TCP RST. `sh lab/uplink-reset.sh` checks this in both directions, from fibre to 4G and back, and verifies that new connections complete conditional HTTP requests through the new exit.

## Provider routing lab

The separate `lab/bgp.yaml` project uses only documentation addresses and AS
numbers. Its `hub` and API are stand-ins, not Gatepost; this project runs neither
the main lab's uplink watcher nor its API allowlist. `venue-edge` uses static
defaults and 4G SNAT, not BGP; the drill selects the default route.

| Range | Owner / use |
| --- | --- |
| `192.0.2.0/26` | Lab link addressing only, not the 4G operator's advertised prefix |
| `192.0.2.0/29` | Venue–fibre access: edge `.2`, AS 64496 `.3` |
| `192.0.2.8/29` | Venue–4G access: edge `.10`, AS 64497 `.11` |
| `192.0.2.16/29` | Fibre–4G peer link: AS 64496 `.18`, AS 64497 `.19` |
| `192.0.2.24/29` | 4G–transit: customer AS 64497 `.26`, provider AS 64498 `.27` |
| `192.0.2.32/29` | Transit–data centre: provider AS 64498 `.34`, customer AS 64500 `.35` |
| `192.0.2.40/29` | Fibre–data centre: provider AS 64496 `.42`, customer AS 64500 `.43` |
| `192.0.2.48/29`, `192.0.2.56/29` | Reserved, unused lab links |
| `192.0.2.128/25` | 4G operator AS 64497; venue SNAT address `192.0.2.130/32` |
| `198.51.100.0/24` | Fibre operator AS 64496; venue block `198.51.100.0/29`, edge `.2`, hub `.3` |
| `203.0.113.0/24` | Data centre AS 64500; router `.2`, API `.10` |

AS 64498 originates no prefix. The mobile operator routes `192.0.2.130/32`
over its access link to `192.0.2.10`; the fibre operator routes the venue `/29`
to `192.0.2.2`. The `/29` and `/32` stay within their operators: only the owning
`/24` and `/25` are announced with BGP. Docker bridges reserve the first usable
address of each subnet; all host defaults point to the lab routers instead.
See the [routing lab instructions](README.md#provider-routing-lab) for the
looking glasses and the path/SNAT drill.

The main lab's `backup-router` translating the hub to `10.77.30.3` stands for
what this routing lab shows with `192.0.2.130`.

## Reproduce the evidence

Build the base image with `./scripts/dev.sh build-image` if needed, then start the lab with `docker compose -f lab/compose.yaml up -d --build`. Run `sh lab/venue-network.sh` with the lab already running. It waits up to 30 seconds for both reserved addresses and both gate daemons, then writes and checks the following files under `lab/captures/venue-network/`. Each successful file prints `<file>: ok`; the first failed check stops the script with a one-line message and a non-zero exit status. Packet times are relative to the first packet in each capture; temporary files inside the containers are removed.

- `kernel.txt`: the hub's kernel name, release and machine architecture from `uname -srm`.
- `firewall.txt`: the router's FORWARD rules, including the drop from the guest segment to `10.77.0.0/16`.
- `dhcp.txt`: DHCP client log lines prefixed by gate name, checking `.11` and `.12` were leased by `10.77.10.53`.
- `arp-gateway.txt`: gate1's broadcast ARP request for its gateway, the router's MAC reply, the neighbour entry and a ping reply with TTL 64.
- `traceroute.txt`: gate1 reaches `10.77.10.2` at hop 1 and the hub at `10.77.20.10` at hop 2.
- `ttl.txt`: gate1's echo request to the hub with TTL 1 and the router's ICMP time-exceeded reply.
- `port-unreachable.txt`: a connected UDP socket sends one datagram to the hub's unused port 7999 and receives `ConnectionRefusedError`.
- `icmp.txt`: the hub's ICMP reply saying UDP port 7999 is unreachable.
- `guest.txt`: the guest phone gets a reply from its gateway `10.77.40.2` with TTL 64, and no reply to two pings each to the hub and gate1; the router's guest rule counts exactly those four packets.

Run `sh lab/address-conflict.sh` separately with the lab running: it connects a laptop to the gates segment, has it take gate1's address, and checks gate1's state and conflict log, the router's neighbour entry, and recovery after the laptop leaves. Its output on this lab is kept in `incident.txt`.
