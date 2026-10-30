[English](0020-keep-path-mtu-feedback-and-check-each-gate-list.md) | 简体中文

# ADR 0020：保留路径 MTU 反馈并核对每台闸机的票单

- 状态：已接受
- 日期：2026-10-30
- 决策者：Ingrid Larsen、Yuki Tanaka、Ben Carter
- 被咨询人：Aisha Rahman（路由器改动的安全审查）、Mateo Rossi（闸机票单版本与下载日志）、Noah Williams（演练）、Wang Hao（季票单）、Fatima Zahra（场馆）

## 背景

[ADR 0019](0019-authenticate-devices-with-mutual-tls.zh-CN.md) 将票单放在双向 TLS 状态端口。[北入口事件复盘](../postmortems/2026-10-24-north-entrance-ticket-list.zh-CN.md) 记录了事件和实验室测量：闸机在线且能扫码，较大的新票单却过不了它所经的链路。10 月 26 日周一，`feat(lab): add the north entrance segment` 和 `test(lab): show north gates keep their old list behind a path-MTU black hole` 让这一差异可以复现。

10 月 27 日周二，`fix(lab): let the venue router return fragmentation-needed to the hub` 恢复路径 MTU 反馈；`fix(gated): log the phase and bytes of a failed list download` 与 `test(gate-hub): show an aborted ticket reply is counted as 200` 暴露了诊断上的缺口。10 月 28 日周三，`fix(gate-hub): count only completed ticket replies` 和 `feat(gated,gate-hub): report each gate's installed list version in its heartbeat` 让交付结果和各闸机安装的版本可见。

10 月 29 日周四，`feat(lab): publish the season list as signed text` 提供了演练所用的较大季票单。10 月 30 日周五，`test(gate-hub): show a ticket only in the synced season list is rejected` 与 `fix(gate-hub): decide with and serve the verified season list` 让放行判断和提供的票单一致；`test(lab): show a north gate behind a path-MTU black hole holds the TLS status port`、`test(gate-hub): show one stalled client holds the TLS status port for every gate` 和 `fix(gate-hub): serve the TLS status port from four workers` 处理了共用监听端口受阻的问题。Ingrid、Yuki 和 Ben 接受本决定。

## 决定

1. 场馆路由器向发送方返回 ICMP“需要分片”（type 3 code 4），仍丢弃其他“目的不可达”消息。网络规划记录每个路由网段的 MTU。
2. 每台闸机在心跳中报告已安装票单的版本（ETag）以及上次确认该票单的时间。hub 显示并导出每台闸机的 `current`、`stale` 或 `unknown` 状态；未报告版本时记为 `unknown`，不算错误。
3. `/tickets` 回复全部发送完毕才计为 200，否则计为 `status="incomplete"`。闸机下载失败时记录所处阶段和已收到的字节数。
4. hub 用同一份已验证季票单进行放行判断并提供下载：SHA-256 必须等于 ETag，整份票单须按启动文件规则成功加载，文件及其目录都须同步到磁盘。拒绝的票单不启用，下一轮再试。hub 仍将票据签名检查交给闸机，这沿用 ADR 0018 和 [ADR 0019](0019-authenticate-devices-with-mutual-tls.zh-CN.md) 的第 6 条限制。
5. 8444 端口由四个工作线程和容量为 16 的队列服务。队列满时关闭新连接，并计入 `gatepost_status_queue_full_total{listener="status"}`。供员工使用的 8081 端口仍为单线程。期限仍为每一步 2 s、每条连接 10 s。

## 考虑过的方案

- 在北入口链路上限制 TCP MSS：这会掩盖路径的真实 MTU，还须在每条路径上维护。未采用。
- 降低 hub 或闸机的 MTU：为修复一条路径而改变所有路径。未采用。
- 按文件年龄判断闸机票单：收到 304 回复后文件年龄仍会增长，也不能说明票单是不是最新。选择比较版本。
- 缩短 8444 票单回复的期限，或给闸机的取票周期加抖动：更短的期限会把 hub 绑到闸机的 300 ms 限制；抖动不能缩短单条连接的占用时间。选择增加工作线程；复盘仍将抖动列为待办。

## 后果与已知限制

1. 较小的回复可能掩盖中断。hub 将回复交给内核；所有写入返回后，就计为完整。在场馆实验室（Linux `7.0.14-linuxkit`，`net.ipv4.tcp_wmem` 为 `4096 16384 4194304`），闸机发出请求后既不接收也不确认，内核在 5 次运行中每次仍接受 30,750 字节：起初一次接受 24,984 字节，第一个 2 s 步骤后又接受 5,766 字节。`ss` 显示 `Send-Q` 为 30,750，发送缓冲为 `tb46080`。这些字节包括 342 字节的响应头、三条各 8214 字节的记录，以及后续 5,766 字节。每条 8214 字节记录承载 8192 字节票单，因此内核接受了约 30 KB 票单，约为 175 至 180 行、每行 170 至 174 个字符。这样小的票单即使闸机已经断开，也可能整体交给内核并计为 200。实验室季票单大得多，约 3.5 MB（3,488,890 字节），因此 `status="incomplete"` 对它有意义。这个界限取决于内核及其设置。
2. `CONFIG` 不携带 MAC。hub 接受闸机上报的票单版本。持有该闸机证书和私钥的人可以为其虚报票单状态；见 [ADR 0019](0019-authenticate-devices-with-mutual-tls.zh-CN.md) 的第 3、4 条限制。
3. 闸机仍在扫码循环中同步下载票单，限时 300 ms。要在此期限内接收完整的 3,488,890 字节票单，链路至少需要约 93 Mbit/s（3,488,890 × 8 / 0.3 s）；加上 TLS 握手还需要更快。在较慢链路上，闸机只能通过 304 回复维持旧票单。将下载移出扫码循环由 Mateo Rossi 负责，尚未排期。
4. 卡住的连接仍可占用一个 8444 工作线程最多 10 s；客户端请求后停止读取或断电时，测得占用 4 至 6 s。四条这样的连接会让其他连接等待；持有闸机证书的人也可以故意这样做。8081 仍为单线程。
5. 闸机按对齐的 20 s 周期取票，没有抖动。
6. 路由器只放行 type 3 code 4；若其他路径丢弃它，就会再次形成黑洞。闸机票单状态和未完成计数能显示这类路径，但不能修复它。
7. hub 用已验证季票单作放行判断，但仍不检查票据签名；ADR 0018 和 [ADR 0019](0019-authenticate-devices-with-mutual-tls.zh-CN.md) 第 6 条的限制没有改变。本 ADR 不取代 ADR 0019 的任何部分。
