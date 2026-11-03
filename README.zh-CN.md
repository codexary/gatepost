[English](README.md) | 简体中文

# Gatepost

## Gatepost 是什么

Gatepost 是 Elsworne 的场馆入场系统。闸机上的 Linux 设备运行 `gated`，读取条码，控制指示灯和转闸。场馆断网时，它仍能根据本地票单放行。场馆的 `hub` 将负责协调各台闸机并分发票单；`libgate` 管理本地票单。

1.0.0 版本包含[离线票据签名](docs/security/ticket-signing.zh-CN.md)、[设备 TLS](docs/adr/0019-authenticate-devices-with-mutual-tls.zh-CN.md)、[双上行与 NAT](docs/adr/0017-add-a-backup-exit.zh-CN.md)及[北入口诊断](docs/adr/0020-keep-path-mtu-feedback-and-check-each-gate-list.zh-CN.md)。部署前请阅读 [SECURITY.zh-CN.md](SECURITY.zh-CN.md)。

## 快速开始

安装 Docker。在仓库根目录编译调试版本，然后进入构建容器：

```sh
./scripts/dev.sh build debug
./scripts/dev.sh shell
```

在容器内运行两台闸机的演示：

```sh
python3 scripts/quick-start.py build/debug/gated-test build/debug/gate-hub-test
```

演示使用 `gated-test` 和 `gate-hub-test` 构建，它们允许明文通信；生产构建则必须配置设备证书。程序启动场馆 `hub`，让北门和南门扫描同一张测试票，结果依次为 `ACCEPT`、`REJECT`。接着它停止 `hub`，让北门扫描另一张票，显示断网时的 `ACCEPT` 和连接状态日志。构建容器中的一次实际运行输出了决定和守护进程的原始日志：

```text
north: ACCEPT
south: REJECT
north, hub stopped: ACCEPT
time=1793674200093081 level=INFO event=connection_open gate=unknown peer=127.0.0.1:35176
time=1793674200093160 level=INFO event=scan gate=north ticket=GP-000000000000 result=ACCEPT decision_us=2
time=1793674200093205 level=INFO event=connection_close gate=north peer=127.0.0.1:35176
time=1793674200093273 level=INFO event=connection_open gate=unknown peer=127.0.0.1:35188
time=1793674200093367 level=INFO event=connection_open gate=unknown peer=127.0.0.1:35190
time=1793674200093370 level=INFO event=connection_close gate=north peer=127.0.0.1:35188
time=1793674200093435 level=INFO event=scan gate=south ticket=GP-000000000000 result=REJECT decision_us=1
time=1793674200093490 level=INFO event=connection_close gate=south peer=127.0.0.1:35190
time=1793674200093554 level=INFO event=connection_open gate=unknown peer=127.0.0.1:35198
time=1793674200093198 level=INFO event=hub_link gate=north state=online
time=1793674200093889 level=WARN event=hub_link gate=north state=offline reason=refused
time=1793674200093482 level=INFO event=hub_link gate=south state=online
time=1793674200093496 level=INFO event=scan gate=south ticket=GP-000000000000 result=REJECT reason=hub_rejected
```

南门那次扫描，hub 记 `result=REJECT`，南门自己再记一行 `reason=hub_rejected`，这是闸机每次拒绝扫描都会写的诊断。每台闸机大约每秒检查一次与 `hub` 的连接，所以输出里可能有不属于任何一次扫描的 `connection_open`、`connection_close`，条数随时序变化。

设备安装可按[软件包与设备配置](docs/operations/packages.zh-CN.md)使用 CPack 构建独立的 Debian 软件包，并配置加固的 systemd 单元。发布工作流构建软件包、生成 Syft SBOM，并用 Trivy 扫描构建和实验镜像。[日志兼容性](docs/operations/logging.zh-CN.md)说明 journal 和入场记录。

## 扫描器监督与 systemd

输入 `exit` 离开容器。要观察指示灯和转闸动作，可使用团队的独立仓库 [`gatepost-sim`](https://github.com/codexary/gatepost-sim)；通信格式见[模拟器协议](docs/device/simulator-protocol.zh-CN.md)。

## 构建与测试

`./scripts/dev.sh test debug` 在固定的 Linux 构建镜像中运行测试。还可以使用 `release`、`asan` 和 `tsan` 配置。镜像包含排查问题所需的 gdb 和 strace。

`hub_integration` 和 `hub_link_logs` 让闸机连接一个无法解析的主机名，并预期解析立即失败。它们要求名字服务器会应答或直接拒绝；如果配置的名字服务器把查询静默丢弃，比如隔离的机器上容器退回到公共解析器时，这两项都会超时。

在 Linux 的 Docker Engine 上，容器以 root 身份写出 `build/` 和 `lab/runtime/`。之后在宿主上往这两处写文件的脚本，如 `scripts/ticket-leaks.sh`、`scripts/ticket-paging.sh`、`scripts/lookup-locality.sh` 和 `lab/two-gate-scan.sh`，会因 `Permission denied` 停下。先运行 `sudo chown -R "$USER" build lab/runtime`，再重跑脚本。Docker Desktop 会把文件属主映射成当前用户，不受影响。


## 各部分如何协作

`gated --hub HOST:PORT` 对本地已知且格式正确的条码向 hub 请求决定。闸机对每个 hub 请求设置 300 ms 期限；请求失败时，闸机用自己的已用票集合决定，并关闭网络 LED。成功的响应具有决定权，并打开该 LED。未知或格式错误的条码在本地拒绝。hub 不可达期间，两台闸机可能各自放行同一张票一次；hub 收到持久化离线报告后检测这一重复，并在 `/status` 显示数量。每台闸机在打开继电器前将放行记录追加到文件并执行 fsync；hub 恢复后通过带 frame 的 TCP 协议上传报告。首次创建记录文件时还会同步父目录，确保断电后文件名仍然存在。如果闸机运行期间离线日志被截短或替换，闸机会记录 `offset_reset`，再从头上传，hub 会忽略已保存的报告。`GATEPOST_HUB` 是环境变量回退设置。`tests/test_hub_integration.py` 启动两台真实闸机连接同一个 hub，检查在线决定、离线放行和 LED。

`gated` 会监管读取扫描器的子进程。父进程保留票单及已使用标记，读取进程重启后不会丢失。收到 SIGCHLD、SIGHUP 或 SIGTERM 时，自唤醒管道会唤醒父进程。`READY=1` 只表明读取进程已启动且 `exec` 成功，不能证明硬件已连接。`lab/systemd/gated.service` 提供重启限制、看门狗和系统日志接入。默认情况下，`gated` 从标准输入逐行读取条码，每次扫描向标准输出写一行 `ACCEPT` 或 `REJECT`。实体扫描器可用 `--scanner tty:/dev/ttyACM0`，设备输出可用 `--outputs gpio:/dev/gpiochip0`。GPIO 引脚编号由 `GATEPOST_GPIO_GREEN`、`GATEPOST_GPIO_RED`、`GATEPOST_GPIO_RELAY`、`GATEPOST_GPIO_NET` 指定，默认为 0–3。GPIO 实现只在 CI 中编译和做类型检查；设备行为用模拟器验证，没有在实体闸机上验证过。`--scanner sim:HOST:PORT` 和 `--outputs sim:HOST:PORT` 可连接模拟器。用 `--gate-id ID` 标识闸机；`GATEPOST_SCANNER`、`GATEPOST_OUTPUTS`、`GATEPOST_GATE_ID` 是对应的环境变量。

`gate-hub` 用 `GATEPOST_TLS_CA` 指定信任锚文件，`GATEPOST_TLS_CERT` 指定 hub 证书链，`GATEPOST_TLS_KEY` 指定 hub 私钥。生产版 `gate-hub` 必须同时设置三个变量，闸机端口才使用设备证书认证的 TLS 1.3；全部未设置时以 `reason=tls_required` 拒绝启动。单独构建的 `gate-hub-test` 在三个变量均未设置时允许明文。生产版缺少凭据时记录 `level=ERROR event=startup state=failed reason=tls_required`；测试版监听器记录 `state=plaintext`。只设置其中一部分仍会拒绝启动。

`gated --hub HOST:PORT` 也使用这三个变量：`GATEPOST_TLS_CA` 指定用于验证场馆 hub 的信任锚，`GATEPOST_TLS_CERT` 和 `GATEPOST_TLS_KEY` 分别指定闸机自己的证书链和私钥。生产版 `gated --hub` 必须同时设置三项才使用 TLS 1.3，全部未设置时记录 `level=ERROR event=startup state=failed reason=tls_required` 并拒绝启动。单独构建的 `gated-test --hub` 在三项均未设置时允许明文；未配置 hub 时不读取它们。配置不全（`tls_incomplete`）、文件无法读取（`tls_unreadable`）、PEM 无效或证书链不可用（`tls_invalid`）、私钥与证书不匹配（`tls_key_mismatch`），或证书中的闸机 URI 身份缺失、不唯一、格式不合法或与 `--gate-id` 不符（`tls_gate_mismatch`），都会拒绝启动。无论实际连接哪个地址，闸机都按固定名称 `hub.venue.lan` 验证 hub 证书。

`gated --arp-interface IF` 监听指定接口上的 ARP；收到其他设备以闸机当前 IPv4 地址为发送方地址的广播 ARP 时，记录 `event=address_conflict`，因此只有收到这类广播才能发现冲突，并非持续检测，闸机也不会发送 ARP 应答或主动宣告地址来保住该地址。监听需要 `CAP_NET_RAW`（Docker 默认授予，systemd 单元仅授予这一项能力）；不传此选项就不监听，打开监听失败时记录 `event=address_watch state=unavailable`，闸机仍继续验票放行。

`gate-hub TICKETS PORT per-connection|pool` 在本机监听，接受帧格式的 LOOKUP、SCAN、HELLO 和 CONFIG RPC；旧的 `LOOKUP barcode` 与 `SCAN gate-id barcode` 文本行仍暂时兼容。协议探测在 100 毫秒后截止，并关闭未发送完整前四个字节的连接。详见[闸机协议](docs/protocol/gate-protocol.zh-CN.md)。前一种运行模式为每个连接启动一个 `pthread`；`pool` 模式使用八个工作线程和最多容纳 64 个连接的队列。`gated --hub HOST:PORT` 向 `hub` 查询已知门票；不同闸机同时扫描时，以 `hub` 首次放行为准。独立进程定期解析 `hub` 地址，不占用扫描路径；向 `hub` 的请求在 300 毫秒后截止。下载票单是例外：libcurl 自己解析主机名，所以 `--hub` 写的是主机名而 DNS 服务器不应答时，这次下载以及排在它后面的扫描，要等到系统解析器自己放弃（默认 `resolv.conf` 配了两个不应答的服务器时约 20 秒），每 20 秒一次的重新下载也会再等一遍。`--hub` 写 IP 地址可以避开，详见[更新记录](CHANGELOG.zh-CN.md)里的已知问题。无法取得回答时，闸机改用本机的已使用记录；断网期间，两台闸机可能各放行同一张票一次，后续的离线记录上报会让工作人员发现重复入场。

`hub` 用 `mutex` 保护每张票的入场状态；入场性能测试另有基于原子操作 CAS 的模式。票单锁必须先于统计锁获取。统计失败会留下错误日志，但不会撤销已放行的记录，也不会改变扫描结果。`scripts/two-gates-race.py`、`scripts/admission-tsan.sh` 和 `scripts/lock-order-helgrind.sh` 可重现并检查这些并发问题。

收到 SIGHUP 后，`gated TICKETS LOG inline|background` 会重建票单。`inline` 会暂停扫描；`background` 使用 nice 值为 10 的子进程构建，并在两次扫描之间安装。载入器会验证条码，拒绝重复条码；乱序票单会排序，已有序的票单则跳过排序。重建结果先写入临时文件并同步到磁盘，再通过重命名安装。`scripts/sync-latency.sh` 可在单 CPU 限制下比较扫描延迟。

重新加载时，条码字节存放在一块 arena 中，票记录存放在数组中。加载器的 128 MiB 预算包括切换期间的新旧票单，并按 arena 的实际分配大小计算。`tools/memory_churn` 和 `scripts/ticket-leaks.sh` 用于测量和检查内存使用；详见[票单内存](docs/perf/ticket-memory.zh-CN.md)。

体育场票单可用 `tools/gen_binary_tickets.py` 生成已排序的 `.gpb` 文件。`gated` 以只读方式映射记录，用单独的位图保存入场状态，并在 SIGHUP 重新加载时继承这些状态。文件映射的大小单独限制，因为内核可在内存紧张时回收有文件支撑的页；详见[票单分页](docs/perf/ticket-paging.zh-CN.md)。查找在已排序的记录上做二分查找。`scripts/lookup-locality.sh` 把它和紧凑哈希索引作对比，`scripts/scan-order.sh` 测量完整的闸机扫码；[查找局部性](docs/perf/lookup-locality.zh-CN.md)说明 `gated` 为什么保留二分查找。

闸机只有在未配置公钥时才能加载映射的 `.gpb` 票单；签名模式拒绝该路径，而且映射记录只容纳 32 字节的无签名条码，所以签名票使用文本票单。Hub 只加载文本票单。

## 运行与排查

仓库中的门票均为测试数据，可用 `tools/gen_tickets.py` 生成。设备启动时选择扫描器与输出设备。标准输出给出放行结果，标准错误输出给出设备故障；每次拒绝还会写一行带原因的 `event=scan`（见[拒绝诊断](docs/security/ticket-signing.zh-CN.md#拒绝诊断)）。`hub` 向标准错误输出写日志：每次扫描一行 `event=scan`，其中 `time` 是 Unix 时间戳（微秒），`level` 是级别，`gate` 是闸机，`ticket` 是票号（格式错误的输入改记 `length` 字节数），`result` 是决定，`decision_us` 是决定耗时（微秒）。连接建立和关闭各有一行，记录对端地址；收到 `SCAN` 前，闸机标识为 `unknown`。7000 和 8444 端口的握手失败分别记录 `event=tls_handshake state=failed reason=<原因> peer=<地址>` 和 `event=status_client state=handshake_failed reason=<原因> peer=<地址>`；7000 的握手超时记录 `state=timeout peer=<地址>`。地址取自 `accept` 接收的连接。同一监听端口上，同一来源和原因只记一次，直到原因变化或一次握手成功。每个监听端口记住 64 个来源，满时先忘记最久未见的来源。状态连接超时时记一行 `event=status_client state=timeout`，带对端地址和 `held_ms`。8444 队列满时最多每秒记录一行 `event=status_queue state=full peer=<地址>`。`event=admission_unlock_failed state=after_decision` 表示门票互斥锁在作出决定后解锁失败；`event=operation_failed` 表示系统操作失败。`gated` 只在连接状态或断开原因改变时向标准错误输出写一行 `event=hub_link`；状态为 `online` 或 `offline`，断开原因是 `refused`、`timeout`、`resolver` 或下表中的 TLS 原因。地址解析进程仅在状态切换为 `failed` 或 `resolved` 时记录 `event=hub_resolver`。两个守护进程的诊断日志均使用空格分隔的 `key=value` 字段，`time` 为 Unix 时间戳（微秒），并包含 `level` 与 `event`。状态和原因都不变时，不会每次扫描重复记录。闸机独立作出的决定仍写入标准输出和可选的扫描日志。可选的扫描日志文件逐行记录 `barcode=... result=...`（签名模式记 `<字段> result=...`，字段遵循前述拒绝诊断规则），并保持文件打开以减少系统调用。在构建容器内运行 `scripts/scan-syscalls.sh` 和 `scripts/scan-latency.sh`，可查看系统调用与延迟；实测数据见[扫描路径测量](docs/perf/scan-syscalls.zh-CN.md)。

设备连接日志中的 TLS 失败原因如下；续签步骤见[设备证书续签手册](docs/runbooks/renew-device-certificate.zh-CN.md)：

| 原因 | 含义 | 出现位置 |
| --- | --- | --- |
| `certificate_expired` | 对端证书已过期。 | 两端 |
| `certificate_not_yet_valid` | 对端证书尚未生效。 | 两端 |
| `certificate_untrusted` | 对端证书链不受信任。 | 两端 |
| `certificate_invalid` | 其他证书验证或身份错误。 | 两端 |
| `certificate_name_mismatch` | Hub 证书没有 `hub.venue.lan` 名称。 | 闸机 `hub_link` |
| `no_certificate` | 对端未提供客户端证书。 | Hub `tls_handshake` / `status_client` |
| `rejected_by_peer` | 对端发送了致命 TLS 告警；Hub 拒绝闸机证书时，闸机在握手后的首次请求中才得知。 | 两端 |
| `protocol` | Hub 侧其他握手错误。 | Hub `tls_handshake` / `status_client` |
| `tls_handshake` | 闸机侧其他握手错误。 | 闸机 `hub_link` |
| `timeout` | 握手超过期限。 | 闸机 `hub_link`；Hub `tls_handshake` |

启动时若自身证书已过期或尚未生效，程序只记录一次 `level=ERROR event=tls_certificate state=expired` 或 `state=not_yet_valid`。Hub 的 `event=dc_sync state=failed reason=<原因>` 与 `ticket_fetch` 使用同一组取票原因：`timeout`、`connect`、`tls_certificate`、`tls_handshake`、`tls_config`、`connection`、`http`、`install`、`other`。

票单构建开始、完成或失败时，日志写入 `event=ticket_sync`；映射票单切换成功后写入 `event=ticket_reload state=complete`，失败时写入错误级别的 `event=ticket_reload`。连接在 100 毫秒内未发送完整的四个协议字节时，Hub 关闭连接前记录一次 `event=protocol_probe state=incomplete`。旧协议连接会记录带对端地址的 `event=legacy_protocol`。每次尝试只记录一次相应状态变化。

数据中心探测的地址解析状态变为 `resolved`、`stale`、`failed` 或 `recovered` 时写入 `event=dc_dns`。旧地址最多沿用 30 秒；`reason=stale_expired` 表示宽限期结束，`reason=never_resolved` 表示 hub 启动以来这个名字还没解析成功过。`resolved` 是第一次解析成功，`recovered` 是失败之后再次成功。连接状态变化时写入 `event=dc_link state=connected` 或 `state=failed`；连接一直正常、只是换到另一个地址时，写入 `state=connected address=... previous=...`。这项 TCP 探测在配置设备 TLS 时使用 8443 端口，否则使用 8080 端口。`GATEPOST_DC_HOST` 指定探测和同步连接的主机，默认是 `api.elsworne.example`；同步始终按 `api.elsworne.example` 验证证书。探测启动或关闭套接字失败时写入 `event=operation_failed`。

邮件也会报告 hub 的两类故障：探测轮次无法连接数据中心时，主题为 `Data centre unreachable`；已配置的心跳文件停止更新时，主题为 `Uplink watcher stopped`。两者都在持续达到 `alert_after_seconds` 后每次故障只发一封，不发恢复邮件；恢复后重新布防，已发送状态在 hub 重启后仍保留。监视脚本每轮更新文件，hub 读取修改时间作为心跳；shell 没有可移植的方法读取单调时钟，而脚本与 hub 同处一个容器、共用系统时钟。hub 重启后会重新给予一个阈值时长的宽限期。这两类告警分别记录 `event=mail_alert alert=data_centre state=failed/sent` 和 `alert=uplink_watcher state=failed/sent`；闸机告警仍在提交失败时每次故障只写一次 `event=mail_alert gate=... state=failed`，提交并持久化成功后写入 `state=sent`。告警状态文件持续失败及其恢复分别写入 `event=mail_state state=failed` 和 `state=recovered`。告警初始化失败写入 `event=operation_failed`。
测试构建未配置设备 TLS 时，Hub 在 8081 端口通过 HTTP 提供 `/tickets`、`/status` 和 `/metrics`。配置设备 TLS 和 `GATEPOST_STATUS` 后，8081 只提供 `/status` 和 `/metrics`，对 `GET /tickets` 返回 404；同一绑定地址的 8444 端口通过 TLS 1.3 提供票单和其他接口。8081 由一个线程服务员工请求；8444 用四个工作线程处理容量为 16 的队列。场馆有四台闸机（gate1、gate2、north1、north2），每台同时最多保持一条 8444 连接。一台闸机的连接卡住时只占一个线程，其他闸机仍可得到服务；北侧链路故障时，两台北侧闸机最多占住两个线程，余下两个仍能服务场馆内的闸机。如果四个客户端同时卡住，后续连接仍须等待。8444 要求客户端出示场馆 CA 签发的闸机证书，只接受 `Host: hub.venue.lan` 或 `Host: hub.venue.lan:8444`。配置设备 TLS 后，闸机在启动时及之后定期请求 `https://hub.venue.lan:8444/tickets`，实际连接 `--hub` 指定的主机，按 `hub.venue.lan` 验证 hub 证书，并出示自己的设备证书。测试构建未配置设备 TLS 时仍使用 8081：以 `--hub 10.77.20.10:7000` 启动时，请求 `http://10.77.20.10:8081/tickets`，发送 `Host: 10.77.20.10:8081`。可用 `GATEPOST_TICKETS_URL` 覆盖地址；生产构建只接受 `https://` 和 `file://`，`http://` 覆盖地址的警告只在测试构建中出现。Hub 只接受 `GATEPOST_STATUS_HOSTS` 中列出的 Host（默认是 `hub.venue.lan`、`hub.venue.lan:8081`、`127.0.0.1:8081` 和 `localhost:8081`），其他一律回 400。明文闸机按地址连接 hub 时，要把 `<地址>:8081` 加进 `GATEPOST_STATUS_HOSTS`；这个变量会整个替换默认列表，仍要用的名字也要写上。闸机取票开始失败，或连续失败期间原因或阶段发生变化时，记录 `event=ticket_fetch state=failed http=<状态码> curl=<错误码> reason=<原因> phase=<阶段> received=<字节数> expected=<字节数|unknown>`；原因和阶段都相同的失败不重复记录，即使字节数不同也是如此；恢复后记录一次 `event=ticket_fetch state=recovered`。闸机安装新票单时保留已使用状态。配置设备 TLS 后，Hub 持自己的证书通过 8443 端口从 `/season.txt` 同步签名季票单；未配置设备 TLS 时使用 8080 端口。切换前会核对整份文件的 SHA-256 与 ETag 相符、票单符合启动文件的全部装载规则，以及下载文件和所在目录均已同步到磁盘。`/tickets` 与放行决定使用同一份内存票单。成功切换记录 `event=season_list state=installed tickets=<n> used=<n> load_ms=<ms>`；拒收时按 ETag 和原因去重记录 `event=season_list state=rejected reason=digest` 或 `reason=load errno=<n>`。拒收后 Hub 继续使用当前票单，下一轮再试。

Hub 还在员工网络一侧的状态服务上提供 `/metrics`，与闸机 RPC 端口分开。实验环境将其绑定到 `10.77.20.10:8081`；只有员工网段或本机能读取指标。指标名称和标签见[运维指标](docs/operations/metrics.zh-CN.md)。Hub 随票单发送 `X-Content-SHA256`；闸机验证文件内容，并在替换旧票单之前准备 ETag 元数据。

闸机重启后，如果已保存的 ETag 与已安装票单不符，就丢弃 ETag 并记录 `event=ticket_etag state=dropped reason=list_mismatch`，随后重新下载完整票单。

`lab/sigterm_latency.py` 测量各扫描器后端的停止延迟：一组在读取进程空闲时随机发送 SIGTERM，计时到主进程退出；另一组用 gdb 将读取进程停在 `poll` 之前，发送 SIGTERM，从 gdb 脱离前的时间戳计时到读取进程退出。工具需要 gdb；先运行 `./scripts/dev.sh shell` 进入构建容器，再运行 `python3 lab/sigterm_latency.py build/debug/gated 50`。

## 文档

另见[场馆监控](docs/operations/monitoring.zh-CN.md)、[扫描器进程监管](docs/debugging/scanner-supervision.zh-CN.md)、[锁的获取顺序](docs/concurrency/lock-order.zh-CN.md)、[模拟器协议](docs/device/simulator-protocol.zh-CN.md)、[三号闸机崩溃排查](docs/debugging/gate3-crash.zh-CN.md)和[团队成员](docs/team.zh-CN.md)。

