[English](README.md) | 简体中文

# 场馆实验环境

在仓库根目录运行 `./scripts/dev.sh build-image`，再运行 `sh lab/two-gate-scan.sh`。脚本构建实验环境镜像、启动场馆、让两个闸机扫描同一张票，再让 Gate 2 扫描另一张票，检查 `ACCEPT`、`REJECT`、`ACCEPT`，最后执行 `down -v`。

抓包时，运行 `docker compose -f lab/compose.yaml up -d --build`、`sh lab/socket-exchange.sh`，最后运行 `docker compose -f lab/compose.yaml down -v`。抓包目录保存一个 TCP 连接的 `connection.pcap`、文本解码、`ss` 快照和 Linux 内核版本。闸机周期性发送 `STATS` 检查 hub 链路，并驱动 `LED NET`；扫描也使用同一个 hub 地址。若 hub 不应答，闸机在 300 ms 扫描期限内放弃等待，继续本地放行判断。

```mermaid
flowchart LR
  gate1[gate1 10.77.10.11] --> router[router 10.77.10.2 / 10.77.20.2] --> hub[hub 10.77.20.10:7000]
  gate2[gate2 10.77.10.12] --> router
  router --> dc[datacentre 10.77.30.10:8080]
```

Compose 在路由器上设置 `net.ipv4.ip_forward=1`；路由器命令读取并打印 `/proc/sys/net/ipv4/ip_forward`，核对生效值。闸机经 `.10.2` 路由到场馆网段，hub 经 `.20.2` 路由到闸机和数据中心网段。
