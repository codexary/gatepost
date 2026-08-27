[English](udp-reliability.md) | 简体中文

# 场馆网络上的 UDP 可靠性交付

hub 上的测量服务端也会在 `10.77.10.255:7002` 上回答 `DISCOVER`，报出自己的局域网地址；但测量客户端直接发往给定的地址，闸机也不使用这种发现，而是按 `--hub` 给出的地址连接 hub。测量 datagram 为 24 byte：`SCAN`、网络字节序的 32-bit 序号，以及 16-byte 闸机 ID。hub 按来源地址、端口和闸机 ID 分别保存 32 包的接收窗口。超长 datagram、重复序号和窗口外的 datagram 被忽略。ACK 携带已连续收到的最大序号。发送端在 200 ms 后重传未确认的数据，并拒绝超出已发送最大序号的 ACK。

在场馆实验环境中运行 `sh lab/udp-window.sh`。脚本发送 100 个 datagram，设置 20 ms 出站延迟和 0%、5% 或 20% 的丢包率。窗口 1 是 stop-and-wait；窗口 8 允许八个包同时在途。原始输出和 Linux 内核版本保存在 `lab/captures/udp-reliability/netem.txt`。每次运行是一次随机样本；比较观察到的重传数与耗时，不把单次吞吐量当作稳定基准。

正式的扫描决定和离线放行报告使用带 frame 的 TCP 闸机协议。闸机给每次离线放行附上持久化 scan ID，在打开继电器前追加记录并执行 `fsync`。hub 恢复后，闸机通过 TCP 上传记录；hub 对 scan ID 只保存一次，并在 `/status` 报告不同闸机对同一张票的放行。UDP 继续用于局域网发现，也用于测量丢包条件下的序号、ACK、重传和窗口机制。
