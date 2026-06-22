[English](README.md) | 简体中文

# 场馆实验网络

在仓库根目录运行 `DOCKER_BUILDKIT=0 docker build -f lab/Dockerfile -t gatepost-venue:local .`，然后运行 `docker compose -f lab/compose.yaml up -d --no-build`。`sh lab/socket-exchange.sh` 将两端的 `ss`、抓包文件及文本解码保存在 `lab/captures/`。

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

实验内核开启 IP forwarding（`/proc/sys/net/ipv4/ip_forward` 为 `1`），router 的 iptables 设置 `FORWARD ACCEPT`。闸机经 `.10.2` 到 venue；hub 经 `.20.2` 到 gates 和 datacentre。显式路由避免将 Docker bridge 当成实验 router。Python 标准库 HTTP server 无额外依赖，适合作为小型 data-centre stub；之后会换成支持条件请求和 Range 的版本。

`gated --venue HOST PORT INTERVAL` 使用 POSIX socket 连接、发送 `STATS`、读完一行应答并关闭。`gate-hub` 接受连接并返回 `scans=... tickets=...`。`GATEPOST_HOLD_SECS=2` 让 `ss` 能看到连接。
