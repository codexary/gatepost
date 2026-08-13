[English](gate-protocol.md) | 简体中文

# 闸机协议，版本 2

所有整数为无符号、网络字节序。每条 TCP 连接承载零个或多个 frame。16-byte header 后紧跟 `length` 个 payload byte，payload 上限 4096 byte。接收端累积字节，直到 header 和 payload 完整。短读取是正常情况；未收全时连接关闭表示截断。

| 偏移 | 大小 | 字段 |
|---|---:|---|
| 0 | 4 | ASCII `GTP1` magic |
| 4 | 1 | version（当前 `2`，临时兼容 `1`） |
| 5 | 1 | message type |
| 6 | 2 | 保留，必须为零 |
| 8 | 4 | payload length，0–4096 |
| 12 | 4 | request ID，响应原样返回 |

类型：`1 LOOKUP` → `2 LOOKUP_REPLY`、`3 SCAN` → `4 SCAN_REPLY`、`5 CONFIG` → `6 CONFIG_REPLY`、`127 ERROR`。LOOKUP 和 SCAN 的 payload 是无 NUL 的 barcode 字节；响应是 `FOUND`、`MISSING`、`ACCEPT` 或 `REJECT`。CONFIG 的请求为空，响应是 `scans=N tickets=N`。未知类型收到相同 request ID 的 ERROR。magic、保留位或长度非法时关闭连接。

连接状态：connect → 读取 header → 校验长度和版本 → 读取 payload → 执行 → 发送匹配响应 → 重复；EOF 后关闭。客户端等待一秒，最多重试两次，request ID 不变。hub 在每条连接上缓存最后一个响应，使重试的 SCAN 不会重复消费 ticket。重连会清空该缓存；跨重连的持久去重需要后续版本引入持久 scan ID。

一个 release 内，hub 接受 version 1 frame，并以 version 1 回复；version 3 及以上被拒绝。此处 version 1 是先前的*有 framing*版本；早期实验用的文本行协议在本 milestone 退役。兼容窗口在下一个 release 结束。

提交 `2716ad9` 假设一次 `recv` 等于完整 frame。测试提交 `216ba4a` 逐 byte 输入，失败为 `Expected 0 Was -1`。framing buffer 修复后，分段、截断、超长、错误版本及连续 frame 测试通过。
