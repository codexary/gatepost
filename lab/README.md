English | [简体中文](README.zh-CN.md)

# Venue lab

From the repository root, build the image with `./scripts/dev.sh build-image`, then run `sh lab/two-gate-scan.sh`. This script builds the lab image, starts the venue, sends one ticket to both gates and a second ticket to Gate 2, checks `ACCEPT`, `REJECT`, `ACCEPT`, and tears the project down with `down -v`.

For a packet capture, run `docker compose -f lab/compose.yaml up -d --build`, then `sh lab/socket-exchange.sh`, then `docker compose -f lab/compose.yaml down -v`. The capture directory contains the TCP connection that carried the scan of `GP-000000000002` in `connection.pcap`, its text decode with times relative to the first packet, `ss` snapshots taken after it closed, and the Linux kernel release. The gate opens one short connection per exchange, so the capture window also holds its once-a-second `STATS` checks; the script keeps the connection whose payload carries the ticket and stops if none does. Read the saved capture with `tcpdump -nn -ttttt -A -r lab/captures/socket-exchange/connection.pcap`. The gate's periodic `STATS` request checks hub reachability and drives `LED NET`; scans go through the same hub endpoint. A hub that does not answer is abandoned within the 300 ms scan deadline and local admission continues.

```mermaid
flowchart LR
  gate1[gate1 10.77.10.11] --> router[router 10.77.10.2 / 10.77.20.2] --> hub[hub 10.77.20.10:7000]
  gate2[gate2 10.77.10.12] --> router
  router --> dc[datacentre 10.77.30.10:8080]
```

Compose sets `net.ipv4.ip_forward=1` on the router; its command prints `/proc/sys/net/ipv4/ip_forward` to check the applied value. Each gate routes the venue prefix through `.10.2`; the hub routes the gate and data-centre prefixes through `.20.2`.

## DNS

`dnsmasq` at `10.77.20.53` serves venue names and `api.elsworne.example` with a five-second local TTL. Other names are forwarded to Docker's embedded resolver. Run `sh lab/dns-queries.sh` to record local and forwarded answers. Run `sh lab/dns-address-change.sh` to move the API A record from `.30.10` to `.30.11`, reload dnsmasq, and stop the old stub; the script then waits up to 15 seconds for the hub to log `event=dc_link state=connected address=10.77.30.11 previous=10.77.30.10` and fails if it does not. The hub re-resolves after five seconds and on connection failure. Since `getaddrinfo` does not return TTL, the five-second cache setting matches the lab resolver. The hub tries every returned IPv4 address. When a lookup fails it keeps the last good addresses for at most 30 seconds, then logs `event=dc_dns state=failed reason=stale_expired` at `ERROR` and stops using them until a lookup succeeds. Run `sh lab/dns-failure.sh` to exercise this path.
