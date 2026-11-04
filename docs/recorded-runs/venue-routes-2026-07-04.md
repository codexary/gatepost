# Venue routes, 2026-07-04

- Run by: Yuki Tanaka
- Commit: `d902b7c60bbc8ed8b0696d284d5ddc76aecfaee4` (`fix(lab): capture the connection that carries the scan`)
- Commands, from the repository root: `docker compose -f lab/compose.yaml up -d --build`, then `docker compose -f lab/compose.yaml exec gate1 ip route`, then `docker compose -f lab/compose.yaml exec hub ip route`
- Output: Routing table of gate1, then of the hub.

The output lines are shown as printed.
输出各行照原样列出。

```text
default via 10.77.10.1 dev eth0 
10.77.10.0/24 dev eth0 proto kernel scope link src 10.77.10.11 
10.77.20.0/24 via 10.77.10.2 dev eth0 
default via 10.77.20.1 dev eth0 
10.77.10.0/24 via 10.77.20.2 dev eth0 
10.77.20.0/24 dev eth0 proto kernel scope link src 10.77.20.10 
10.77.30.0/24 via 10.77.20.2 dev eth0 
```
