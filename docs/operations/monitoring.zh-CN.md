[English](monitoring.md) | 简体中文

# 场馆入口监控

先按[实验环境说明](../../lab/README.zh-CN.md)启动场馆。监控服务可单独启用。在仓库根目录设置 Grafana 管理员密码，再启动两个服务：

```sh
export GATEPOST_GRAFANA_ADMIN_PASSWORD="$(openssl rand -hex 24)"
docker compose -f lab/compose.yaml -f lab/monitoring.yaml up -d --wait prometheus grafana
```

在 `http://127.0.0.1:28080` 打开 Grafana，用 `admin` 和刚设置的密码登录。Prometheus 位于 `http://127.0.0.1:28090`。两个端口都只绑定本机。停止监控并删除其匿名数据卷，同时保留正在运行的场馆服务：

```sh
docker compose -f lab/compose.yaml -f lab/monitoring.yaml rm -sfv prometheus grafana
```

只有包含 `lab/monitoring.yaml` 的命令才需要这个密码；原有实验和演练无需设置。场馆运行期间可执行 `sh lab/monitoring-check.sh`：脚本启动监控服务，逐一检查看板查询和 Grafana 配置，最后只移除这两个服务及其匿名卷。如果任一监控服务已在运行，检查会直接退出，不移除任何服务；先用上面的命令停止监控，再重新运行检查。未设置密码时，脚本会临时生成一个随机密码。

**Venue entrance** 看板读取 hub 员工网络一侧的 `/metrics`。Prometheus 每五秒抓取 `10.77.20.10:8081`，所有面板都限定 `gate-hub` 抓取任务。

| 分组 | 面板 | 值班时怎么读 |
| --- | --- | --- |
| Traffic | Scans per second by gate and result | 按闸机比较放行、重复票拒绝、未知票拒绝和错误的每秒次数。 |
| Errors | Ticket HTTP errors | 按状态显示 `/tickets` 除 200、206、304 外的响应。`incomplete` 表示 hub 没能把响应全部交给内核；响应一旦全部交给内核，即使闸机最终没有收到，也计为 200 或 206，见 [ADR 0020](../adr/0020-keep-path-mtu-feedback-and-check-each-gate-list.zh-CN.md) 的第 1 条限制。`404` 持续增长，说明有闸机向启用 TLS 的 hub 的 8081 端口取票。 |
| Errors | TLS handshake failures | 根据监听端口和原因，区分闸机 RPC 与状态服务的握手失败。 |
| Errors | Rejections by result | 按闸机比较 `reject_used` 和 `reject_unknown`。 |
| Errors | Data-centre sync runs | 比较最近一分钟成功和失败的数据中心同步次数。 |
| Latency | Decision latency p50、p95、p99 | 对照 300 毫秒扫码期限观察决策延迟。 |
| Gate lists | Gate list status | 每台已确认身份并发送心跳的闸机一行：2 为绿色 `current`，1 为红色 `stale`，0 为橙色 `unknown`。`stale` 表示闸机报告的票单与 hub 当前提供的不一致；`unknown` 表示没有报告有效版本，本身不算故障。 |
| Gate lists | Seconds since list confirmation | 结合距上次心跳的秒数判断确认时间。闸机断线后，最后一次报告可能已经过时。 |
| Saturation | Gates heard from in the last 30 s | 统计上次 STATS 或 CONFIG 心跳距今不到 30 秒的闸机数。`gatepost_connected_gates` 统计该时刻仍保持连接的数量；闸机使用短连接，所以这个值通常为 0。 |
| Saturation | Seconds since last heartbeat | 距每台闸机上次 STATS 或 CONFIG 报告的时间；持续增长时检查连接。 |
| Saturation | Worker queue depth | 等待 hub 工作线程处理的闸机连接数。 |
| Saturation | Hub list version | Hub 当前票单的 SHA-256 版本。 |

CONFIG 不携带 MAC，因此票单状态以闸机上报为准。处理 `stale` 时，应同时查看连接状态和心跳间隔。
