English | [简体中文](README.zh-CN.md)

# Venue lab

Run `DOCKER_BUILDKIT=0 docker build -f lab/Dockerfile -t gatepost-venue:local .` from the repository root, then `docker compose -f lab/compose.yaml up -d --no-build`. Run `sh lab/socket-exchange.sh` to save both `ss` views, a packet capture and its text decoding in `lab/captures/`.

```mermaid
flowchart LR
  subgraph G["gates 10.77.10.0/24"]
    g1["gate1 10.77.10.11"]
    g2["gate2 10.77.10.12"]
    rg["router 10.77.10.2"]
  end
  subgraph V["venue 10.77.20.0/24"]
    rv["router 10.77.20.2"]
    h["hub 10.77.20.10:7000"]
  end
  subgraph D["datacentre 10.77.30.0/24"]
    rd["router 10.77.30.2"]
    api["API stub 10.77.30.10:8080"]
  end
  g1 --> rg --> rv --> h
  g2 --> rg
  rv --> rd --> api
```

The router has IP forwarding enabled in the lab kernel (`/proc/sys/net/ipv4/ip_forward` is `1`) and an iptables `FORWARD ACCEPT` rule. Each gate routes the venue prefix through `.10.2`; the hub routes the gates and data-centre prefixes through `.20.2`. These are explicit routes because Docker's default gateways are bridge endpoints, not the lab router. The Python standard-library HTTP server is a small, dependency-free data-centre stand-in; a later HTTP stub adds conditional requests and byte ranges.

`gated --venue HOST PORT INTERVAL` connects with POSIX sockets, sends a `STATS` request and reads a complete line before closing. `gate-hub` accepts the connection and sends `scans=... tickets=...`. `GATEPOST_HOLD_SECS=2` keeps the connection observable by `ss`.
