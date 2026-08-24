[English](udp-reliability.md) | 简体中文

# 场馆 lab 的 UDP scan 可靠性

hub 上的测量服务端也会在 `10.77.10.255:7002` 上回答 `DISCOVER`，报出 `10.77.10.10`；但测量客户端直接发往给定的地址，闸机也不使用这种发现，而是按 `--hub` 给出的地址连接 hub。scan datagram 为八字节：ASCII `SCAN` 加网络字节序 32-bit sequence。hub 回复 `ACK!` 加已连续接收的最大 sequence。它保存最多 32 个乱序 sequence、丢弃重复项，并在缺口补齐后推进 cumulative ACK。发送端 200 ms 后重传未确认 datagram。window 1 是 stop-and-wait；window 8 允许八个在途。新的 UDP source port 开始新的测量 session。这个 lab 服务只支持单个 session，不是生产级身份认证或持久化协议。

下表来自 `lab/captures/udp-reliability/netem.txt`，arm64 Docker Desktop 上的 LinuxKit `7.0.14-linuxkit`。每轮发送 100 个 report。gate1 `eth0` 上的 `tc netem` 增加 20 ms 出站 delay 和所列随机 loss；每行只测一次，因此包含随机波动。吞吐量是每秒收到 ACK 的应用 report 数。

| Loss | Window | Delivered | Retransmissions | Elapsed ms | Reports/s |
|---:|---:|---:|---:|---:|---:|
| 0% | 1 | 100 | 0 | 2576 | 38.82 |
| 0% | 8 | 100 | 0 | 316 | 316.46 |
| 5% | 1 | 100 | 5 | 3677 | 27.20 |
| 5% | 8 | 100 | 34 | 1387 | 72.10 |
| 20% | 1 | 100 | 24 | 7542 | 13.26 |
| 20% | 8 | 100 | 73 | 2516 | 39.75 |

window 在三个 loss 水平都提高吞吐量，但 cumulative ACK 配合整段重传会在缺口出现时浪费报文。20% loss 下，每 100 个 report 重传 73 次。因此生产 scan report 迁移到现有 TCP 闸机协议：它已有有序可靠交付、flow control 和 congestion control。UDP 保留给本地广播 discovery 和这次丢包测量。若要部署专门的 UDP scan channel，还需持久 scan ID、多个并发闸机会话、datagram 认证和 congestion control。
