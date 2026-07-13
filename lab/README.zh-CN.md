[English](README.md) | 简体中文

# 场馆实验环境

在仓库根目录运行 `./scripts/dev.sh build-image`，再运行 `sh lab/two-gate-scan.sh`。脚本构建实验环境镜像、启动场馆、让两个闸机扫描同一张票，再让 Gate 2 扫描另一张票，检查 `ACCEPT`、`REJECT`、`ACCEPT`，最后执行 `down -v`。

抓包时，运行 `docker compose -f lab/compose.yaml up -d --build`、`sh lab/socket-exchange.sh`，最后运行 `docker compose -f lab/compose.yaml down -v`。抓包目录保存承载 `GP-000000000002` 这次扫码的 TCP 连接：`connection.pcap`、以首个包为零点的文本解码、连接关闭后的 `ss` 快照，以及 Linux 内核版本。闸机每次交换各开一条短连接，抓包时间窗里还有每秒一次的 `STATS` 检查；脚本只保留负载中带这张票的那条连接，找不到就报错退出。读取已保存的抓包可用 `tcpdump -nn -ttttt -A -r lab/captures/socket-exchange/connection.pcap`。闸机周期性发送 `STATS` 检查 hub 链路，并驱动 `LED NET`；扫描也使用同一个 hub 地址。若 hub 不应答，闸机在 300 ms 扫描期限内放弃等待，继续本地放行判断。

```mermaid
flowchart LR
  gate1[gate1 10.77.10.11] --> router[router 10.77.10.2 / 10.77.20.2] --> hub[hub 10.77.20.10:7000]
  gate2[gate2 10.77.10.12] --> router
  router --> dc[datacentre 10.77.30.10:8080]
```

Compose 在路由器上设置 `net.ipv4.ip_forward=1`；路由器命令读取并打印 `/proc/sys/net/ipv4/ip_forward`，核对生效值。闸机经 `.10.2` 路由到场馆网段，hub 经 `.20.2` 路由到闸机和数据中心网段。

## DNS

`dnsmasq` 位于 `10.77.20.53`，以五秒的本地 TTL 提供场馆名字和 `api.elsworne.example` 的解析，其他名字转发到 Docker 内置 resolver。运行 `sh lab/dns-queries.sh` 记录本地及转发应答。运行 `sh lab/dns-address-change.sh`，把 API A 记录从 `.30.10` 改为 `.30.11`，重新加载 dnsmasq，并停止旧 stub；脚本随后最多等 15 秒，要求 hub 记录 `event=dc_link state=connected address=10.77.30.11 previous=10.77.30.10`，否则以失败退出。hub 在五秒后及连接失败时重新解析。`getaddrinfo` 不返回 TTL，所以代码中的五秒缓存设置与实验 resolver 一致。hub 依次尝试解析返回的每个 IPv4 地址。解析失败时，最多再用上次可用的地址 30 秒，然后以 `ERROR` 级别记录 `event=dc_dns state=failed reason=stale_expired`，停止使用这些地址，直到解析恢复。运行 `sh lab/dns-failure.sh` 测试这个路径。
