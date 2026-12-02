[English](gate-protocol.md) | 简体中文

# 闸机协议，版本 2

所有整数为无符号、网络字节序。每条 TCP 连接承载零个或多个 frame。16-byte header 后紧跟 `length` 个 payload byte，payload 上限 4096 byte。接收端累积字节，直到 header 和 payload 完整。短读取是正常情况；未收全时连接关闭表示截断。

配置 `GATEPOST_TLS_CA`、`GATEPOST_TLS_CERT` 和 `GATEPOST_TLS_KEY` 后，hub 的闸机端口只在 TLS 1.3 内传输帧协议，并要求客户端提供闸机证书。证书的 URI SAN `urn:elsworne:gatepost:gate:<id>` 指定闸机身份；首帧必须是携带相同 id 的 HELLO，扫描 MAC 信封和报告中的闸机字段也必须与之相符。三个变量全部未设置时，端口保留明文模式；只设置其中一部分会拒绝启动。在 hub 和闸机上将 `GATEPOST_TLS_SERVER_NAME` 设为 hub 证书中的同一个 DNS 名称（默认 `hub.venue.lan`）。闸机按它验证 hub 并出示自己的设备证书；hub 用它校验 TLS 取票服务的 HTTP Host 标头。

| 偏移 | 大小 | 字段 |
|---|---:|---|
| 0 | 4 | ASCII `GTP1` magic |
| 4 | 1 | version（当前 `2`，临时兼容 `1`） |
| 5 | 1 | message type |
| 6 | 2 | 保留，必须为零 |
| 8 | 4 | payload length，0–4096 |
| 12 | 4 | request ID，响应原样返回 |

类型：`1 LOOKUP` → `2 LOOKUP_REPLY`、`3 SCAN` → `4 SCAN_REPLY`、`5 CONFIG` → `6 CONFIG_REPLY`、`7 HELLO` → `8 HELLO_REPLY`、`9 REPORT` → `10 REPORT_REPLY`、`127 ERROR`。LOOKUP 和 SCAN 的 payload 是无 NUL 的 barcode 字节；响应是 `FOUND`、`MISSING`、`ACCEPT` 或 `REJECT`。CONFIG 在取票单成功后携带 `list=<64 位小写 SHA-256 十六进制值> confirmed_age=<整秒数>`；票单已安装但本次启动后尚未确认时只携带 `list=<64 位小写 SHA-256 十六进制值>`；没有已验证的票单时携带 `list=none`。可选的确认时间为 0 到 31536000 的十进制整数。尚未升级的闸机仍可发送空 CONFIG。响应始终为 `scans=N tickets=N`；payload 无效时，hub 仍正常响应并记录警告，将该闸机的票单状态记为未知。若尚未升级的 hub 对非空 CONFIG 回复 ERROR，闸机会在同一连接上补发一次空 CONFIG。HELLO 携带闸机 ID，并刷新 hub 的连接监视状态。REPORT 携带 `<scan-id> <gate-id> <barcode>`；scan ID 是持久化的 128-bit 随机值，以 32 个小写十六进制字符表示。hub 在回复 `RECORDED` 前对报告日志执行 fsync。同一 scan ID 的相同数据再次发送时得到相同回复，不产生第二条记录；该 ID 携带不同内容时收到 ERROR。hub 比较不同闸机 ID 对同一条码的离线放行，并在 `/status` 显示重复数量。扫描决定和报告使用 TCP；UDP 仅用于场馆网络的可靠性交付测量。未知类型收到相同 request ID 的 ERROR。magic、保留位或长度非法时关闭连接。

连接状态：connect → 读取 header → 校验长度和版本 → 读取 payload → 执行 → 发送匹配响应 → 重复；EOF 后关闭。闸机对每次扫描 RPC 使用总计 300 ms 的截止时间。hub 为每条连接缓存最近八个请求及响应。同一 ID 与相同类型、payload 的重试得到缓存响应；相同 ID 携带不同内容时收到 ERROR。重连会清空缓存。离线报告使用独立且持久的 scan ID。

明文模式下，Hub 根据连接的前四个字节选择协议：`GTP1` 使用帧格式，其他字节使用旧的文本行协议。探测期限为 100 毫秒；只发送不到四个字节的客户端会被关闭，并留下 `event=protocol_probe state=incomplete` 日志，因此无法无限期占用线程池。帧格式闸机在 SCAN 前发送 HELLO，让 Hub 能按闸机归属扫描和连接指标。运营方升级旧闸机后，下一个主版本移除文本行协议。在兼容期，Hub 为旧协议连接记录对端地址，并在 `/status` 中统计此类连接，让工作人员找到尚未升级的闸机。version 1 的帧也在同一兼容期内被接受；version 3 及以上被拒绝。

通过 `GATEPOST_MAC_KEY_DIR` 配置闸机密钥后，文本行协议的 `SCAN` 会回复 `ERROR`，闸机必须改用携带 MAC 的二进制协议。
