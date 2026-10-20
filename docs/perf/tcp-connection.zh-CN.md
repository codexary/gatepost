[English](tcp-connection.md) | 简体中文

# 不良场馆网络上的 TCP 连接

`lab/captures/tcp-network/` 中的原始记录来自 Ubuntu 24.04 虚拟机（Linux `6.8.0-151-generic`，aarch64），记录里带内核版本。第一节的下载中断实验在 Apple 芯片宿主上的 Docker Desktop（Linux `7.0.14-linuxkit`，aarch64）里做。

## 下载途中消失的闸机

`lab/status-stall.sh` 在 hub 上发布一份 20 万张票的票单，让 gate2 持自己的证书、用 64 KiB 的接收缓冲通过 8444 上的 TLS 开始下载，然后用 `iptables` 把这条连接上的收发都丢掉，就像断电一样。之后每五秒从 hub 本机询问 8081 的 `/status`，并由 gate1 持自己的证书询问 8444 的 `/status`；结束时打印 hub 的发送队列，以及切断以来 gate1 的 `ticket_fetch` 日志和 hub 的 `status_client` 日志。hub 的状态连接在一次读写中连续两秒没有任何字节进展时会被切断，整条连接最多十秒（ADR 0015）。内核在等满两秒后往往还会收下几个字节，这算一次进展，期限就重新开始；所以实验中切断后，卡住的那个监听端口第一次回应 `/status` 要等 3.6 到 3.9 秒，hub 记下整条连接从 accept 起的 `held_ms` 在 4200 左右（启用设备 TLS 之前在 8081，之后在 8444）。`WATCH=<秒数>` 设定观察多久，默认 30 秒。

## 重启与 TIME_WAIT

Hub 在绑定监听 socket 前设置 `SO_REUSEADDR`。重启实验建立连接、发送非法请求、关闭连接，并立即在同一端口重启 hub。接着在实验自己的普通监听 socket 上重复两次重启：这一端先关闭连接，所以停在 `TIME_WAIT`。前后两个监听 socket 都不设 `SO_REUSEADDR` 时，新的绑不上这个端口（`EADDRINUSE`）；都设了就可以。旧的那个也得设，因为留在 `TIME_WAIT` 的连接沿用接收它的监听 socket 的设置。结果见 `restart.txt`。

## 空闲连接上消失的对端

`lab/tcp-keepalive.py` 用的是实验自己在 hub 上开的监听端口（7900），不是 hub 的监听端口：hub 的连接靠期限来限制。它先打印内核的保活默认值，再在接受的 socket 上设 `TCP_KEEPIDLE=2`、`TCP_KEEPINTVL=1`、`TCP_KEEPCNT=3`，用 `iptables` 切断 gate1 这一侧的空闲连接，每半秒在 hub 上取一次 `ss -tio`。`keepalive.txt` 记录保活计时器、探测次数和连接关闭所需时间。预期在切断后约五秒发现：空闲两秒，再每秒一次、共三次探测。按内核默认值，第一次探测要等两个小时。录到的这一次，`ss` 里的探测计数在切断后 2.3 到 4.5 秒之间从 1 增到 3，切断后 5.097 秒连接关闭，`recv` 报 `Connection timed out`。

## 不再读取的接收方

`lab/tcp-zero-window.sh` 在 hub 的回环上连起实验自己的两个 socket（7901 端口）：接收方缓冲只有 4096 字节且从不读取，发送方一直写。`zero-window.pcap` 和 `zero-window.txt` 保存抓包及 `tshark` 解码，可核对通告窗口降为零和发送方的窗口探测包。`tshark` 将这些回退一个序号的包标作 “TCP Keep-Alive”；结合发送端的 persist 计时器（抓包里第一次探测在零窗口后 0.21 秒发出，之后的间隔依次是 0.42、0.86、1.67 秒，每次加倍），可以判断它们是窗口探测。只要接收方还回应，探测就一直继续，所以一个连着却不读的对端会一直拖住发送方，直到应用自己放弃。零窗口表示接收方施加背压，单凭它不能判定丢包。

## 拥塞链路

场馆路由器的 `tc` 令牌桶将数据中心链路限制在 20 Mbit/s。`congestion.txt` 在同一条限速 20 Mbit/s 的链路上分别完成 Reno 和 CUBIC 下载，记录每秒的发送方 `ss -ti` 拥塞窗口、完整传输的字节数和耗时，并附内核、机器与 UTC 时间戳。这次实验里启用的拥塞算法只有 `reno` 和 `cubic`（`tcp_available_congestion_control`），实验就比较这两种。录到的这一次，两次下载都以 HTTP 200 收完 64,000,032 字节，Reno 用了 36.1 秒，CUBIC 用了 27.9 秒；Reno 在开头的丢包恢复里慢了下来。一次下载的差别不能说明哪种算法在所有网络上更快。CUBIC 的取样从 202 段一路升到 638 段。
