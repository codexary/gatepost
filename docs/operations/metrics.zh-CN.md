# Hub 指标

图表及值班解读见[场馆监控](monitoring.zh-CN.md)。

Hub 在员工网络一侧的 8081 端口通过 `GET /metrics` 提供 Prometheus 0.0.4 文本格式。配置设备 TLS 后，同一绑定地址的 8444 端口向持有场馆 CA 签发的闸机证书的客户端提供相同接口。场馆实验中，`GATEPOST_STATUS_BIND=10.77.20.10` 将状态服务绑定在员工网络，闸机 RPC 使用 7000 端口。指标接口允许本机及符合 `GATEPOST_STAFF_PREFIX=10.77.20.` 的来源访问。未配置设备 TLS 时，闸机可通过 8081 获取 `/tickets`。配置设备 TLS 后，8081 对 `GET /tickets` 返回 404，闸机须持证书从 8444 获取票单；在这样的 hub 上，`gatepost_http_requests_total{route="tickets",status="404"}` 如果还在涨，说明仍有客户端从 8081 取票单，通常是没配设备 TLS 的闸机，或者 `GATEPOST_TICKETS_URL` 设成了 `http://` 地址的闸机；闸机网段不能读取 `/metrics`。实际部署时，应把状态服务绑定在仅供员工使用的接口，并把前缀设为该网络。Hub 使用容量有上限的 C 语言进程内采集器，不增加依赖。最多保留 64 个不同的闸机标签；标签中的非法字符会替换为 `_`。超过上限的新闸机不会留下票单状态记录，也没有该闸机的票单指标序列；原有扫描和连接指标仍按既有方式处理超额闸机。闸机未报告版本时显示 `unknown`，这不表示发生错误。

| 名称 | 类型 | 标签 | 含义 |
| --- | --- | --- | --- |
| `gatepost_scans_total` | Counter | `gate`、`result`（`accept`、`reject_used`、`reject_unknown`、`error`） | 按闸机和结果统计 Hub 的扫描决定；无效扫描请求计入错误。 |
| `gatepost_decision_seconds` | Histogram | `gate`、桶的 `le` | 从收到 SCAN 行到作出决定的时间。累积桶为 1、5、10、25、50、100、300 毫秒及 `+Inf`，同时提供 `_sum` 和 `_count`。300 毫秒桶对应闸机扫描期限。 |
| `gatepost_connected_gates` | Gauge | `gate` | 已确认身份的闸机 RPC 连接打开时为 1，否则为 0。尚未确认身份的连接记作 `unknown`。 |
| `gatepost_connected_gates_count` | Gauge | 无 | 当前已确认身份且保持 RPC 连接的闸机数。 |
| `gatepost_last_stats_age_seconds` | Gauge | `gate` | 距该闸机最近一次文本 `STATS` 或帧格式 CONFIG 的秒数；首次收到之前不显示。 |
| `gatepost_gate_list_status` | Gauge | `gate`、`status`（`current`、`stale`、`unknown`） | 每个已确认身份并发送 CONFIG 或文本行 STATS 心跳的保留闸机输出三条序列，恰有一条为 1。未确认身份的连接没有票单序列。最近报告的 SHA-256 与 hub 当前提供的票单一致时为 `current`；报告其他版本或 `list=none` 时为 `stale`；没有有效版本报告（包括空 CONFIG、无效 CONFIG 和文本行闸机）时为 `unknown`。 |
| `gatepost_gate_list_confirmed_age_seconds` | Gauge | `gate` | 已确认身份的闸机报告的确认时间加上报告后经过的整秒数；未报告确认时间或票单状态未知时不显示。未确认身份的连接没有票单序列。 |
| `gatepost_ticket_list_info` | Gauge | `version` | 当前 Hub 票单的值恒为 1；版本号是十六进制 SHA-256。 |
| `gatepost_ticket_list_age_seconds` | Gauge | 无 | 当前内存票单装载后经过的秒数。 |
| `gatepost_dc_sync_attempts_total` | Counter | `outcome`（`success`、`error`） | 每轮后台同步的结果。轮次结束时，hub 已用数据中心当前季票单作决定，才记 `success`；200 下载并安装、304 确认当前票单都符合。下载、HTTP、校验或安装失败均记 `error`。 |
| `gatepost_worker_queue_depth` | Gauge | 无 | 等待线程池处理的闸机 RPC 连接数。 |
| `gatepost_tls_handshake_failures_total` | Counter | `listener`（`gate`、`status`）、`reason` | 每次 TLS 握手失败都计数，包括日志中被合并的重复失败。`certificate_expired` 为对端证书过期，`certificate_not_yet_valid` 为尚未生效，`certificate_untrusted` 为签发者未知、不受信任或自签链，`certificate_invalid` 为其他证书验证或闸机身份错误，`no_certificate` 为未提交证书，`rejected_by_peer` 为对端发送致命告警，`protocol` 为其他 TLS 错误，`timeout` 为握手超时。没有 peer 标签；固定的 16 条序列全部输出，未发生的值为零。 |
| `gatepost_status_queue_full_total` | Counter | `listener`（`status`） | 四个工作线程都在忙、等待队列也已有 16 条连接时，新到达 8444 的连接未经处理便被关闭的次数。 |
| `gatepost_http_requests_total` | Counter | `route`（`tickets`、`health`、`other`）、`status` | 状态服务按路径和响应状态统计 HTTP 请求。`status` 通常是响应码；客户端未完整收到 `/tickets` 响应时记为 `incomplete`，且这个值仅用于 `route="tickets"`。每次 `/tickets` 请求只计一次。`/metrics` 不计入；`/status` 标为 `health`，仪表盘可以从票务流量中排除。 |

Hub 的票单响应同时携带 ETag 与 `X-Content-SHA256`；闸机安装前会核对下载内容。新票单和 ETag 元数据先写入临时文件；若元数据重命名失败，闸机会恢复旧票单。重启后，闸机会计算已安装票单的 SHA-256，并与已保存 ETag 中的摘要比较。两者不符时会丢弃 ETag，记录 `event=ticket_etag state=dropped reason=list_mismatch`，下一次请求便重新下载完整票单。即使两次重命名之间断电，也能这样恢复。
