[English](tcp-connection.md) | 简体中文

# 不良场馆网络上的 TCP 连接

`lab/captures/tcp-network/` 中的原始记录来自 Ubuntu 24.04 虚拟机（Linux `6.8.0-151-generic`，aarch64），记录里带内核版本。第一节的下载中断实验在 Apple 芯片宿主上的 Docker Desktop（Linux `7.0.14-linuxkit`，aarch64）里做。

## 下载途中消失的闸机

`lab/status-stall.sh` 在 hub 上发布一份 20 万张票的票单，让 gate2 用 64 KiB 的接收缓冲开始下载，然后用 `iptables` 把 gate2 在这条连接上的收发都丢掉，就像断电一样。之后每五秒在 hub 本机上问一次 `/status`；结束时打印 hub 的发送队列，以及切断以来 gate1 的 `ticket_fetch` 日志和 hub 的 `status_client` 日志。hub 给每条状态连接的每次读写两秒、整条连接十秒（ADR 0015），所以切断后大约两秒内，监听端口就会重新回应。`WATCH=<秒数>` 设定观察多久，默认 30 秒。

## 重启与 TIME_WAIT

Hub 在绑定监听 socket 前设置 `SO_REUSEADDR`。重启实验建立连接、发送非法请求、关闭连接，并立即在同一端口重启 hub。接着在实验自己的普通监听 socket 上重复两次重启：这一端先关闭连接，所以停在 `TIME_WAIT`。前后两个监听 socket 都不设 `SO_REUSEADDR` 时，新的绑不上这个端口（`EADDRINUSE`）；都设了就可以。旧的那个也得设，因为留在 `TIME_WAIT` 的连接沿用接收它的监听 socket 的设置。结果见 `restart.txt`。

## 拥塞链路

场馆路由器的 `tc` 令牌桶将数据中心链路限制在 20 Mbit/s。`cwnd.txt` 记录票务文件下载时发送端的 `ss -ti` 样本。这次实验里启用的拥塞算法只有 `reno` 和 `cubic`（`tcp_available_congestion_control`）。这些样本展示该限速条件下的单次 CUBIC 行为，不构成性能对比。
