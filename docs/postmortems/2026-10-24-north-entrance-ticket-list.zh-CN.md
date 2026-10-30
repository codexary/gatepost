[English](2026-10-24-north-entrance-ticket-list.md) | 简体中文

# 2026-10-24 北入口票单事件：无责复盘

- 日期：2026-10-30
- 参与：Ingrid Larsen（技术负责人）、Yuki Tanaka（网络）、Aisha Rahman（安全）、Noah Williams（演练）、Mateo Rossi（闸机）、Ben Carter（hub）、Wang Hao（数据中心）、Grace Kim（活动运营）、Fatima Zahra（场馆）

## 摘要与影响

10 月 24 日周六开门前，hub 像往常一样取得当天的票单并重启。北入口是为这场活动设置的独立网段，所经链路的 MTU 为 1400；入口防火墙丢弃 ICMP“目的不可达”消息，其中包括“需要分片”。north1 和 north2 一直在线，也能扫码，却对当天售出的票回答 `not_in_list`；其他入口可以放行这些票。Fatima 引导持票人改走东入口，并保留闸机日志。没有人收到告警。

北入口闸机能连上 hub，却收不到穿过这段链路的新票单正文。下文的数字来自事后的实验室复现，不代表持票人在现场等了多久，也不代表受影响人数。

## 时间线

- 2026-10-24 周六开门前：hub 取得当天票单并重启。north1 和 north2 保持在线，但把新售出的票判为 `not_in_list`；其他入口正常放行。Fatima 让受影响的持票人改走东入口，留下闸机日志；无人收到告警。
- 2026-10-26 周一：Ingrid 把 10 月 3 日复盘中已经逾期的数据中心告警事项转交 Ben Carter，与 Noah Williams 合作，期限为 10 月 29 日。Yuki 按现场配置把北入口网段和防火墙加入实验室。Noah 用 `lab/north-entrance.sh` 复现：MTU 1400 时输出 `result: north1 new list FAIL (not installed within 90 s; gate1 installed it)` 和 `result: north1 new ticket FAIL (GP-900000000003 not_in_list)`；MTU 1200 时握手也失败，还输出 `result: north1 hub link FAIL (offline during old-ticket scan)`。
- 2026-10-27 周二：Yuki 修改 `lab/compose.yaml`，让路由器向 hub 返回“需要分片”，Aisha 完成复核。原样重跑演练，两个 MTU 下都输出 `result: north1 ok`。Mateo 在 `tests/test_ticket_fetch_progress.py` 中让下载失败日志说明进度；实验室黑洞后的 north1 记录 `event=ticket_fetch state=failed http=200 curl=28 reason=timeout phase=body received=0 expected=17706`。Ben 用 `tests/test_ticket_reply_count.py` 证明，中途断开的票单回复仍被计为 200。
- 2026-10-28 周三：hub 改为只把完整回复计为 200，其他计为 `status="incomplete"`。Mateo 和 Ben 让闸机在心跳中报告已安装的票单版本，hub 将其与当前版本比较（`tests/test_gate_list_version.py`）。Wang 和 Yuki 为场馆实验室加入 Prometheus、Grafana（`lab/monitoring.yaml`）。Ben 从闸机票单状态中去掉了未识别连接造成的“unknown”行。
- 2026-10-29 周四：Noah 的 `lab/dc-alert.sh` 表明，数据中心不可达或上行监视脚本停止时都无人收到通知。Ben 为两种情况加入邮件告警，Yuki 补上监视脚本的心跳。Wang 让数据中心以文本形式发布签名的季票单；实验室票单含 20000 张票，大小为 3,488,890 字节。
- 2026-10-30 周五：Noah 的 `tests/test_hub_season_reload.py`、`tests/test_hub_served_list.py` 和 `tests/test_hub_tickets_send_change.py` 暴露出 hub 本周运行版本的四个问题：`result: season-only ticket still rejected 10 s after a successful sync (successes=1)`、`result: /tickets served the changed file while the hub decides with the list it loaded`、`result: grown file: sent 1048576 bytes beyond Content-Length 21473706`、`result: shrunk file: sent 10736690 of 21473706 body bytes and counted the reply as 200`。Ben 让 hub 用同一份不可变的、已验证季票单作判断和对外提供票单。Noah 改为通过数据中心更新演练票单。随后，`lab/status-stall-blackhole.sh` 显示，北入口闸机丢失的下载会占住 hub 当时一次只服务一条连接的 TLS 状态端口 8444；即使网络正常，停止读取的客户端也能造成同样情况。Ben 将 8444 改为四个工作线程和容量为 16 的队列。当天下午，团队召开复盘会。

## 原因与发现

闸机每次扫码和链路检查都会新建 TLS 连接。hub 首轮握手发出 1,250 字节 TLS 记录（`lab/captures/socket-exchange/tls-connection.txt`），组成一个 1,302 字节 IP 包（`lab/captures/socket-exchange/tls-connection.pcap`）；大小取决于证书链。它小于 MTU 1400，所以闸机可以保持在线并扫码。票单正文却装在 1500 字节的包里发出，被北入口链路丢弃。入口防火墙过滤了“需要分片”，路由器便无法通知 hub 改发较小的包。实验室把 MTU 降到 1200 后，连握手也过不去，因此那次复现呈现为闸机离线，而不是只缺新票单。

现场留下的证据是闸机日志；旧票单没有触发告警。周五修复 hub 之前，`/tickets` 提供的是磁盘上当时的文件，而放行判断仍使用启动时加载的票单。闸机取到的票单可能与 hub 判断用的票单不同。这是另一个发现，并非北入口丢包的原因。实验室现在能通过未完成回复的指标和闸机票单版本状态看见下载中断、安装过期；数据中心与监视脚本的邮件告警也结清了上次复盘的逾期事项。

## 恢复测量与行动

路由器改动后，北入口原样演练在两种 MTU 下均通过。这些是实验室结果，没有测出现场恢复用了多久。闸机的 `phase=body received=0 expected=17706` 日志说明 HTTP 响应头已经到达，票单正文却一个字节也没收到，可与握手失败区分。hub 现在把中断回复计为 `status="incomplete"`，并比较闸机报告的已安装版本与当前版本，能显示交付未完成或闸机仍在使用旧票单。已验证季票单的同一份不可变副本同时用于放行判断和 `/tickets`，也消除了周五测试暴露的文件变化问题。

在 `lab/status-stall-blackhole.sh` 中恢复黑洞，并使用 3,488,890 字节的季票单后，一台北入口闸机丢失的下载每隔 20 s 就占住 hub 当时一次只服务一条连接的 TLS 状态端口 8444 约 6.1 s（`held_ms` 为 6126 至 6161）。场馆闸机的 `/status` 请求要等同样久，票单下载在 300 ms 后超时。hub 换上新票单后，场馆闸机分别用了 18、38、58 s，或超过 60 s 才安装。约 6 s 是三步，每步最多等 2 s：hub 每次写入前都会重新设定发送期限，前两次只写出了一部分，第三次一个字节也没写出去。即使网络健康，客户端停止读取也能这样占住端口。

8444 改为四个工作线程、容量为 16 的队列后，同一实验室演练中，`/status` 最长等待 0.05 s。每台北入口闸机仍各占一个工作线程约 6.1 s，但两台场馆闸机都在 hub 更新后 18 s 安装了新票单。这个改动让卡住的下载不再拖累其他闸机，但那次下载本身仍然完不成。

未完成事项：

| 行动 | 负责人 | 期限 | 状态 |
|---|---|---|---|
| 在 ADR 0020 中记录闸机仍在扫码循环里同步下载票单，期限为 300 ms。3,488,890 字节的正文若要在限时内收完，链路至少约需 93 Mbit/s（3,488,890 × 8 / 0.3 s），加上 TLS 握手还需更快；较慢的链路只能靠 304 回复维持旧票单。将下载移出扫码循环由 Mateo Rossi 负责，目前未排期。 | Ingrid Larsen 和 Yuki Tanaka | 2026-10-30 | 未完成 |
| 复查仍由单线程服务的 8081 端口；该端口只供工作人员使用。 | Ben Carter | 尚未排期 | 未完成 |
| 为闸机对齐的 20 s 取票周期加入抖动，避免同时请求。 | Mateo Rossi | 尚未排期 | 未完成 |

## 学到的事

闸机在线、扫码连接成功，不能证明更大的票单也能穿过同一条路径。防火墙的 ICMP 规则让 hub 无从得知北入口链路的 MTU，而较小的握手包掩盖了差异。闸机票单版本、未完成回复计数和下载进度日志让这类问题有了可见证据。随后对季票单和停止读取的客户端的测试还表明，票单一致性和共用状态端口也会影响其他入口的放行。实验室改动降低了这些影响；扫码循环内下载的限时、工作人员端口和同步取票周期仍需处理。
