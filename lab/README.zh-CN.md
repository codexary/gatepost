[English](README.md) | 简体中文

# 场馆实验环境

需要启用 Prometheus 和 Grafana 时，参见[场馆监控说明](../docs/operations/monitoring.zh-CN.md)。场馆运行期间执行 `sh lab/monitoring-check.sh`，可检查预置看板；脚本结束后只移除监控服务。

实验环境运行四台闸机，其中 north1 和 north2 位于北入口。

在仓库根目录运行 `./scripts/dev.sh build-image`，启动实验前必须先运行 `sh lab/keys.sh`。它在 `gatepost-build:current` 镜像中构建并运行 `ticket_sign`，将测试密钥对、`season1` 公钥文件和 `event7` 的 100 张签名票组成的票单写入 `lab/keys/generated/`，文件权限均为 `0600`。重复运行保留原密钥对；需要轮换时运行 `sh lab/keys.sh --rotate`。重新生成前先停止实验，完成后重新创建容器。Git 和镜像构建均排除该目录。真实条码由数据中心签发，这些密钥仅用于实验。签名所需的文件中，闸机挂载公钥文件和签名票单，hub 挂载票单。`keys.sh` 还为每台闸机生成独立的 32 字节 MAC 密钥，在生成目录的 `hub/<gate>.hex` 和 `gate/<gate>.hex` 各存一份（权限 0600，除非指定 `--rotate`，否则保留已有密钥）；hub 以只读方式挂载全部闸机密钥，每台闸机只挂载自己的密钥。

`keys.sh` 还会在 `lab/keys/generated/tls/` 下生成仅供实验使用的 Ed25519 根 CA、场馆中间 CA 和设备证书；已有完整证书集会保留，除非指定 `--rotate`，缺少部分文件则报错退出。若保留的证书集中任一证书在七天内到期，它会列出相应文件，并提示 `Device certificates expire within 7 days; stop the lab, run sh lab/keys.sh --rotate, then recreate its containers.`。根私钥留在 `offline/`，永不挂载到服务，`issuer/` 也不挂载；各服务目录（`hub/`、`gate1/`、`gate2/`、`north1/`、`north2/`、`dc/`、`dc2/`）仅存放该服务的私钥、证书链及作为信任锚的根证书。hub 和四台闸机启动时使用 `lab/keys/generated/tls/` 中各自的设备证书，每个服务只以只读方式挂载自己的目录，7000 端口上的闸机通信因此使用 TLS。只替换一台设备的步骤见[设备证书续签手册](../docs/runbooks/renew-device-certificate.zh-CN.md)。

运行 `sh lab/two-gate-scan.sh`，脚本会准备密钥并启动场馆，让两个闸机扫描同一张签名票，再让 Gate 2 扫描另一张票，检查 `ACCEPT`、`REJECT`、`ACCEPT`，最后执行 `down -v`。

抓包时先运行 `sh lab/keys.sh`，再运行 `docker compose -f lab/compose.yaml up -d --build`、`sh lab/socket-exchange.sh`，最后运行 `docker compose -f lab/compose.yaml down -v`。请使用新启动的实验环境，期间不要进行其他扫码。脚本在 gate1 的 `eth0` 上抓包，送入签名票单中的第三个条码。送入前先记下 hub 日志的行数，随后只查新增日志，找到这次扫码的 `event=scan gate=gate1 ticket=<id>`。承载扫码的连接必须在该行之前有 `connection_open`，之后有同一 `peer=10.77.10.11:<port>` 的 `connection_close`，且关闭行的闸机编号为 `gate=gate1`。连接由 hub 日志定位，不再通过负载中的条码查找。闸机每秒还会建立链路检查连接；找不到扫码、连接尚未关闭，或有多个端口都可能承载这次扫码时，脚本会报错退出。

结果写入 `lab/captures/socket-exchange/` 下的 `tls-connection.pcap` 和 `tls-connection.txt`，同时刷新 `kernel.txt`、`gate-ss.txt`、`hub-ss.txt`。文本文件由 `tshark` 解码，只列出 TLS 记录距首包的时间、传输方向、内容类型和长度，不含负载字节。每条记录分别取类型：TLS 1.3 加密记录用 `tls.record.opaque_type`（值为 23），明文记录用 `tls.record.content_type`，保持记录顺序，并将类型与该条记录的长度配对。仓库中原有的 `connection.pcap` 录制于启用设备 TLS 之前；它和 `connection.txt` 都保留不动，作为明文对照。

前后两份抓包使用同一套检查：按 TCP 连接和方向分别重组负载，依据序号处理分段与重传，遇到缺口就断开，不把两侧字节拼起来。输出用 yes/no 表示能否看到 `GTP1`、`gate1` 和条码标记（`GP1|`，或旧格式的 `GP-` 后接 12 位数字）。新抓包还会报告本次票号是否可见，以及两个方向各有多少条 TLS application-data 记录。新增的 `after connection duration ms: <N.N>` 行表示所选连接从首个 SYN 到最后一个包的耗时，单位为毫秒，保留一位小数。脚本不会打印负载字节、票号值、MAC 或密钥。明文对照缺少任一标记、TLS 抓包暴露任一标记或本次票号、任一方向没有 TLS 应用数据，都会以非零状态退出。抓包丢包或解码失败也会使检查失败。抓包必须只有一条 TCP 流，双方都发过 SYN，两个方向都有负载，并且至少出现一个 FIN 或 RST。闸机发出 `close_notify` 和 FIN 后关闭 socket；hub 随后发来 `close_notify` 时，闸机内核会回复一个无害的 RST。hub 的 FIN 不一定能在 RST 之前被抓到，因此两个演练都接受 FIN 或 RST 作为连接结束的标志。

一次运行的输出如下：

```text
before GTP1 visible: yes
before gate1 visible: yes
before barcode visible: yes
after GTP1 visible: no
after gate1 visible: no
after barcode visible: no
after ticket id visible: no
after TLS application-data gate1->hub: 6
after TLS application-data hub->gate1: 8
after connection duration ms: 3.6
```

闸机周期性发送帧格式的 `HELLO` 和 `CONFIG` 检查 hub 链路并驱动 `LED NET`；CONFIG 还会报告已安装票单的版本，以及可用时的确认时间。扫描使用同一个 hub 地址。若 hub 不应答，闸机在 300 ms 扫描期限内放弃等待，继续本地判断。

实验环境启动后，运行 `sh lab/device-tls.sh`，先核对 hub 的 `/tickets` 响应正文 SHA-256 与数据中心 `/season.txt` 的 ETag 一致，再检查工作人员笔记本无法从明文 8081 或不带客户端证书的 TLS 8444 读取票单，以及闸机扫码的抓包中看不到闸机编号和票号。现在两项检查都应通过。检查 2 要求同一条 TCP 流的两个方向都有负载，且至少出现一个 FIN 或 RST。

实验环境启动后，运行 `sh lab/tls/record.sh`，将简短文本记录写入 `lab/captures/device-tls/`：各设备证书链的验证结果、gate1 在 7000 上通过 TLS 1.3 收到的 HELLO 和 CONFIG 回复、在 8444 上持证获取票单的 HTTP 状态及字节数、hub 在 8443 上从数据中心替身取得的 200 与带 ETag 条件请求的 304，以及去掉 `time=` 的 hub `dc_sync` 和 `dc_link` 日志。缺少预期回复时脚本失败；输出不含密钥、条码或票号。

运行 `sh lab/status-stall.sh`，让 gate2 在 8444 端口通过 TLS 下载票单时停住。默认使用数据中心原有的 20000 张票；设置 `STALL_EXTRA` 后，脚本会自行签署指定数量的新票，经数据中心发布，再制造停滞。默认 `STALL_EXTRA=0` 时，单靠约 3.5 MB 的季票单就足以在本实验中占住 hub 的发送端；只有在更快的机器上整份票单已发完、停滞尚未出现，导致演练不再报告发送端被占住时，才调高 `STALL_EXTRA`。脚本先打印 hub 实际提供的票数和字节数，然后每五秒分别由 hub 查询 8081 的 `/status`、由 gate1 持证书查询 8444 的 `/status`，最后报告 hub 的发送队列及相关日志。`WATCH` 设置观察时长。收尾恢复数据中心额外票文件的原内容，等待 hub 和所检查的闸机装回原票单，并撤销网络规则。

四台闸机都运行时，执行 `sh lab/status-stall-blackhole.sh`。脚本移除路由器允许发送“需要分片”ICMP 的规则，将北侧接口 MTU 设为 1400，再通过数据中心发布三张新签名票；随后由 gate1 连续 60 秒探测 8444 的 `/status`，列出超过一秒的等待、hub 与场馆闸机日志、两台场馆闸机是否装上新票单，以及 hub 的 8081 `/status` 用时。只要有一次等待超过一秒，就报告 8444 被占住并以 1 退出；全部在一秒内应答则以 0 退出，环境不符或收尾失败以 2 退出。收尾停止探测，恢复 MTU 和原样的 OUTPUT 链，还原额外票文件，重启 hub 清除学到的路径 MTU，并等待四台闸机装回原票单。即使网络正常，下载时停止读取的客户端也会占住 8444 的四个工作线程之一。

```mermaid
flowchart LR
  gate1[gate1 10.77.10.11] --> router[router 10.77.10.2 / 10.77.20.2] --> hub[hub 10.77.20.10:7000]
  gate2[gate2 10.77.10.12] --> router
  router --> dc[datacentre 10.77.30.10:8080/8443]
  hub --> backup[backup-router 10.77.20.3 / 10.77.30.3] --> dc
```

hub 仅接入工作人员网段，地址为 `10.77.20.10`；闸机与 hub 之间的双向流量都经过路由器。Compose 在两台路由器上设置 `net.ipv4.ip_forward=1`；路由器命令读取并打印 `/proc/sys/net/ipv4/ip_forward`，核对生效值。闸机经 `.10.2` 路由到场馆网段，hub 经 `.20.2` 路由到闸机和访客网段。hub 到数据中心的两条路由分别经 `.20.2`（metric 100）和 `.20.3`（metric 400）。hub 等两台路由器的 NAT 规则就绪后才启动；若任一路由添加失败，启动流程立即停止。

服务包括：`router`（光纤）、`backup-router`（4G）、`hub`、`gate1`、`gate2`、`dhcp`、`guest-phone`、`staff-laptop`、`dns`、`mail`、`dc` 和 `dc2`。

hub 在后台启动 `lab/uplink-watch.sh`，默认按一秒周期运行 `ping -m 48 -c 1 -W 1 10.77.30.10`，检查数据中心地址的 ICMP 应答，不检查 API。标记 48 即 `0x30`；策略路由通过表 130，让这些检查始终经 `10.77.20.2` 走光纤，即使普通流量已经走 4G。默认连续三次无应答才切到 4G，连续五次应答才切回光纤；相反的结果会清零连续计数。`GATEPOST_UPLINK_FAILURES` 和 `GATEPOST_UPLINK_SUCCESSES` 可将这两个阈值设为正整数；启动日志记录实际采用的值，切换日志记录触发切换的连续次数。

四个网段：闸机网段 `10.77.10.0/24`；staff 网段 `10.77.20.0/24`，接工作人员设备和 hub；数据中心网段 `10.77.30.0/24`；以及 guest 网段 `10.77.40.0/27`，接供应商和访客的设备。路由器丢弃从 guest 网段发往场馆内部 `10.77.0.0/16` 各网段的全部流量。两台闸机从 `10.77.10.53` 上的 DHCP 服务器获取按 MAC 保留的 `.11` 和 `.12` 地址；动态地址池为 `.100`–`.120`，Docker 自行分配的地址限定在 `10.77.10.128/25`。地址保留无法阻止设备手动填写地址，因此必须将其他设备隔离在闸机网段之外；这由场馆的交换机配置保证，实验环境不模拟这部分配置。

网段与设备的分配见[网络规划](NETWORK-PLAN.zh-CN.md)，运行 [`sh lab/venue-network.sh`](venue-network.sh) 可生成并检查网络记录。

实验环境启动后，运行 `sh lab/address-conflict.sh`，让笔记本接入闸机网段并占用 gate1 的地址，检查 gate1 的状态及其与 hub 之间的通信路径。

实验环境启动后，运行 `sh lab/ticket-trust.sh`。脚本先确认两台闸机均配置了公钥和活动，再通过数据中心发布三项额外条码：未签名条码、签名覆盖的字段被改动一个字符的条码，以及为 `event8` 签发的条码。它等待 hub 安装新票单，并核对 gate1 装上了 8444 实际提供的版本。合法的 `event7` 签名对照票必须在线放行，hub 有扫描日志，闸机没有拒绝原因；三项注入条码在 hub 可达与不可达时分别必须以 `malformed`、`signature_invalid`、`event_mismatch` 拒绝，且 hub 没有扫描日志，共六项检查。断开后重扫已用对照票，必须得到 `already_used` 且 hub 没有扫描日志，以证明闸机在本地判定，而非收到 `hub_rejected`；演练只输出票号、旧格式条码或字节数，不输出完整签名条码。收尾恢复数据中心额外票文件的原内容，等待 hub 和闸机装回原票单，并还原离线日志与通信。请单独运行，避免其他扫码或票单改动干扰检查。

四台闸机都运行时，执行 `sh lab/north-entrance.sh`，或用 `MTU=1200 sh lab/north-entrance.sh` 选择另一档 MTU。脚本只把路由器朝北入口的接口设为指定 MTU，保持防火墙配置不动，并打印 OUTPUT 链中的 ICMP 规则供观察。输出先写故障，再写开门前提：数据中心发布三张新签名票，hub 随后安装新票单，无须重启。环境检查包括 hub 实际提供的票单及其前 100 张票与生成票单一致、北侧接口及 MTU、未使用的旧票、三张新票签发成功、north1 放行旧票，以及 gate1 在 hub 安装后 90 秒内装上新票单并放行 `GP-900000000002`。环境不符、意外错误或收尾失败都以 2 退出。两档 MTU 的三项判定相同：旧票扫码时 north1 的 hub 链路在线且 hub 留有扫码记录；north1 在同一 90 秒期限内装上新票单；north1 放行此前未扫过的 `GP-900000000003`。失败项依次打印 `result:` 并以 1 退出；全部通过时只打印 `result: north1 ok`，以 0 退出。开门时扫描 `GP-900000000001` 的结果、north1 的取票日志、hub 安装后和结束时的 `/tickets` 计数，以及 1200 时旧票是否离线放行，都只供观察。收尾恢复路由器接口的 MTU，核对 OUTPUT 链未变，还原数据中心额外票文件及 north1 的离线记录，等待 hub 装回原票单；随后重启 hub 清除缓存的路径 MTU，发生过离线放行时也重启 north1。最后检查 hub 重新见到四台闸机、各闸机装回原票单，以及 hub 到两台北入口闸机的路由。请单独运行，避免其他扫码或票单变动干扰结果。

实验环境启动后，运行 `sh lab/uplink-failover.sh`。脚本根据 `10.77.30.2/24` 找到主路由器的数据中心接口，在该接口上丢弃 INPUT、OUTPUT 及双向 FORWARD 流量。它检查接口仍为 UP、直连路由仍在，以及 hub 仍能 ping 通 `10.77.20.2`。`staff-laptop` 经光纤访问 `10.77.30.10:8080` 的请求必须超时；使用笔记本可保证这项检查始终经过断点，不受 hub 是否已经切换影响。检查 1 要求数据中心存在请求日志，且来源只能是 `10.77.30.2` 或 `10.77.30.3`；检查 5 要求备用路由与切换日志同时出现；检查 6 要求最新的 `dc_link`、`dc_sync` 状态分别为 `connected`、`available`，并且断线期间新增来自 `10.77.30.3` 的请求。移除断点后，检查 7 要求恢复光纤路由及上述正常状态；若曾记录切到备用出口，还须有切回光纤的日志。未能切换或服务不可用都记为失败，故障状态日志则仅作为观察记录。

检查 1 还会在断线前让 `staff-laptop`（`10.77.20.30`）访问 API，要求 curl 返回 7，确认未获授权的来源被拒绝。两台路由器的源 NAT 规则只匹配 hub，笔记本的请求保留原地址；API 白名单由数据中心团队维护。

运行 `sh tests/test_uplink_watch.sh` 无需 Docker，该测试也已注册到 CTest，用来检查连续三次失败和连续五次成功的切换阈值。`GATEPOST_UPLINK_PROBE` 指定替代 ping 的可执行文件，接收相同的带标记 ping 参数；`GATEPOST_UPLINK_INTERVAL_MS` 用非负整数设置毫秒间隔（默认 1000，设为零则不等待）；可选的 `GATEPOST_UPLINK_MAX_PROBES` 用正整数限定检测次数。配置无效时，脚本记录一行 ERROR 日志并以非零状态退出。

实验环境启动后，运行 `sh lab/uplink-flap.sh`，在主路由器的 FORWARD 链上，对 `10.77.20.10` 发往 `10.77.30.10` 的 ICMP echo-request 每四个丢弃一个，规则至少保留 60 秒，要求出口切换次数为零且最终仍走光纤；零星丢包不会达到连续失败的切换阈值。

实验环境启动后，运行 `sh lab/uplink-reset.sh`，先建立连接并取得 304，待出口切换后，再用同一 socket 发送请求；检查旧连接被重置，并抓包确认 RST 来自数据中心。脚本分别检查光纤切到 4G 及切回光纤两个方向，同时要求新连接收到 304，且数据中心日志新增来自新出口的请求。

## 运营商路由实验

`lab/bgp.yaml` 是独立的 YAML Compose 项目，名为 `gatepost-bgp`，主实验的
`lab/compose.yaml` 不加载它。先运行 `sh lab/keys.sh`，供 API 替身加载数据中心证书；
再准备好 `gatepost-venue:local` 镜像。如需构建，运行
`./scripts/dev.sh build-image`，再运行 `docker compose -f lab/compose.yaml build hub`。
然后在仓库根目录执行：

```sh
docker compose -f lab/bgp.yaml up -d
sh lab/bgp/looking-glass.sh fibre 203.0.113.0/24
sh lab/bgp/looking-glass.sh mobile 203.0.113.0/24
sh lab/bgp-paths.sh
docker compose -f lab/bgp.yaml down -v
```

`198.51.100.3` 上的 `hub` 只负责发送 curl 请求；`203.0.113.10` 上的 `api` 运行
`lab/stub.py`，读取场馆镜像中已有的 `/src/lab/data/tickets.gpb`。两者都是替身，
不是 Gatepost 本身。这里不运行主实验的出口监视脚本，也不安装主实验的 API 白名单。
`venue-edge` 不运行 BGP，演练脚本通过删除和恢复光纤默认路由选择出口。
它的两条默认路由中，光纤的 metric 为
100，4G 的 metric 为 400。4G 接口上的 SNAT 将场馆 `198.51.100.0/29` 内的源地址
转换成 `192.0.2.130`。

光纤运营商 AS 64496 通告 `198.51.100.0/24`，与它对等互联的 4G 运营商 AS 64497
通告 `192.0.2.128/25`。AS 64498 为 64497 和数据中心 AS 64500 提供上游转接；
数据中心向 64496、64498 两家上游通告 `203.0.113.0/24`。转接网络不通告自有前缀。
客户、对等方和上游学来的路由，local preference 分别为 200、100、50。
向对等方或上游只通告自有及客户路由，不在对等方与上游之间、或两家上游之间转送路由。
链路地址与运营商前缀的归属见[地址规划](NETWORK-PLAN.zh-CN.md#运营商路由实验)。

looking glass 脚本先校验运营商名称和 IPv4 前缀，再原样输出该运营商的
`show ip bgp PREFIX` 查询结果，代表运营商公开的只读路由查询页。打印会话信息前，
演练最多轮询等待 60 秒，直到两家 looking glass 都查到 `203.0.113.0/24` 的最佳路径。
随后读取并打印每台路由器的原始 `show bgp summary`，其中包含收到的前缀数，
再执行检查 1：此时每个会话都必须为 Established。接着打印原始路径并检查：
光纤最佳 AS_PATH 须为 `64500`；4G 最佳路径须为 `64496 64500`，并存在可用但未被
选中的 `64498 64500`。只有解析结果满足这些条件，才得出两条出口都经过 AS 64496
的结论：接入段独立，正常路径却共用光纤运营商的骨干。实验不消除这一依赖，也不测量
BGP 收敛时间。

回程对照会在 AS 64496 上丢弃场馆光纤接入的双向流量，保持接口 UP，再让场馆使用
4G 默认路由。`fibre-access` 在光纤路由器的网络命名空间中提供 iptables 工具，
不是另一台路由器，也不修改固定版本的 FRR 镜像。去掉 SNAT 后，条件 HTTP 请求须以
curl 状态 28 超时，光纤接入的丢包计数也须增加：回包仍按场馆固定光纤地址块返回。
保持光纤接入中断，恢复 SNAT 后，同一请求须得到 304，API 须新增至少一条来源为
`192.0.2.130` 的请求记录。演练只输出 API 日志中的地址和计数，不打印原始日志行。
清理陷阱移除断点规则、恢复光纤默认路由和 SNAT，中途被打断也会清理；4G 默认路由
始终保留。最后一行报告失败数。

主实验中 `backup-router` 将 hub 的源地址转换为 `10.77.30.3`，对应的就是本路由实验
用 `192.0.2.130` 展示的机制。

## DNS

`dnsmasq` 位于 `10.77.20.53`，以五秒的本地 TTL 提供场馆名字和 `api.elsworne.example` 的解析，其他名字转发到 Docker 内置 resolver。运行 `sh lab/dns-queries.sh` 记录本地及转发应答。运行 `sh lab/dns-address-change.sh`，把 API A 记录从 `.30.10` 改为 `.30.11`，重新加载 dnsmasq，并停止旧 stub；脚本随后最多等 15 秒，要求 hub 记录 `event=dc_link state=connected address=10.77.30.11 previous=10.77.30.10`，否则以失败退出。hub 在五秒后及连接失败时重新解析。`getaddrinfo` 不返回 TTL，所以代码中的五秒缓存设置与实验 resolver 一致。hub 依次尝试解析返回的每个 IPv4 地址。解析失败时，最多再用上次可用的地址 30 秒，然后以 `ERROR` 级别记录 `event=dc_dns state=failed reason=stale_expired`，停止使用这些地址，直到解析恢复。运行 `sh lab/dns-failure.sh` 测试这个路径。

## 邮件告警

hub 从有 frame 的 `HELLO` 消息获取闸机身份，不依靠来源 IP。若已知闸机十秒未报告，hub 通过 STARTTLS 向 Mailpit 提交告警。运行 `sh lab/mail-alert.sh` 停止 Gate 1、抓取 SMTP 交换并检查 Mailpit 消息 API。Mailpit 是本地提交与查看服务；场馆经理通过自己的邮件客户端读取已投递的邮件。

请单独运行 `sh lab/dc-alert.sh`：脚本先切断两台路由器朝数据中心的接口，再恢复连接并强制终止 hub 的出口监视进程。每种故障都应在 20 秒内通过场馆自己的邮件服务器，分别以 `Data centre unreachable` 和 `Uplink watcher stopped` 为主题，从 `alerts@elsworne.example` 向 `manager@elsworne.example` 恰好发出一封邮件；这条通知路径不依赖数据中心链路。这两类告警和闸机离线告警一样，在故障持续达到共同的 `alert_after_seconds` 阈值后每次只发一封，不发恢复邮件；恢复后重新布防，`state_file` 会保留已发送的故障记录，hub 重启也不会重复发送。监视脚本每轮更新 `/tmp/gatepost-uplink.heartbeat`，[hub.conf](hub.conf) 的 `uplink_heartbeat_file` 指向此文件。脚本从 `compose.yaml` 里的 `GATEPOST_UPLINK_HEARTBEAT` 读这个路径；两处必须指向同一个文件，否则 hub 启动一个阈值时长之后就会报 `Uplink watcher stopped`。shell 无法以可移植的方法读取单调时钟，而脚本和 hub 在同一个容器中共用系统时钟，所以用文件修改时间作心跳；hub 重启后重新给予一个阈值时长的宽限期。提交邮件时分别记录 `event=mail_alert alert=data_centre state=failed/sent` 和 `alert=uplink_watcher state=failed/sent`；恢复与否看面板。20 秒由数据中心探测最多 5 秒（连接超时 2 秒、轮次间暂停 3 秒；事故记录为 3.3 秒）、监视进程每秒检查一次、[hub.conf](hub.conf) 中与闸机离线告警相同的 `alert_after_seconds=10` 阈值、告警循环每秒检查一次，以及 `lab/mail-alert.sh` 为提交邮件预留的 4 秒相加而得：5 + 10 + 1 + 4 = 20。两项均恰好收到一封邮件时以 0 退出，判定失败以 1 退出，环境不符或收尾失败以 2 退出；收尾会删除脚本添加的路由器规则，重启 hub，并检查数据中心链路恢复及恰有一个监视进程运行。

实验环境使用 [hub.conf](hub.conf)。部署时把 [config/hub.conf.example](../config/hub.conf.example) 复制到 `/etc/gatepost/hub.conf`，设置 SMTP URL、收件人、发件人、CA 证书路径和状态文件路径；若放在其他位置，用 `GATEPOST_HUB_CONFIG` 指向它。认证提交时设置 `smtp_user` 和 `smtp_password_file`。将密码放在被引用且权限受限的文件里，不要写进配置。hub 原子写入 `state_file`；其目录必须可写并持久保存。若 SMTP 提交回复不确定，hub 可能以同一个稳定的 `Message-ID` 重试。SMTP 提交无法保证 exactly-once 投递，接收系统应按 `Message-ID` 去重。

## HTTP 票单分发

数据中心替身在明文 8080 端口和 TLS 1.3 的 8443 端口提供带 `ETag` 和字节范围的二进制票单。两个端口使用相同的来源地址白名单；8443 还要求客户端出示由场馆 CA 签发、URI 身份为 `hub01` 的 hub 设备证书。配置设备 TLS 后，hub 使用该证书从 `https://api.elsworne.example:8443/season.txt` 同步，并验证 API 名称；未配置时继续使用 8080 上的 HTTP。hub 使用保存的 ETag 续传，检查 `Content-Range` 的起点是否等于部分文件长度，用 ETag 中的 SHA-256 摘要验证整个文件，最后才重命名安装。在场馆实验环境中运行 `sh lab/http-sync-cut.sh`、`sh lab/http-sync-verify.sh` 和 `sh lab/http-sync-chunked.sh`；断线及分块演练走 TLS。

数据中心替身启动时使用实验签名密钥签署文本票单，在两个端口的 `/season.txt` 提供带 `ETag` 和字节范围的下载。实验票单有 20000 张票，格式与闸机使用的签名票单相同，密钥 ID 为 `season1`，前 100 张与 `lab/keys/generated/tickets.txt` 逐行一致。`--season-extra FILE` 会在这份票单后接上调用方已签名、每行以换行符结尾的额外票。启动实验前，`lab/keys.sh` 会创建空的 `lab/dc-runtime/season-extra.txt`；演练脚本往这里写入额外票。只有 `dc` 和 `dc2` 把该目录只读挂载为 `/dc-runtime`，hub 和闸机都看不到它。替身每 0.5 秒检查文件变化，变化后重新发布完整票单；遇到格式错误时保留上一版。只有 `dc` 和 `dc2` 挂载实验签名密钥。hub 从 `/season.txt` 同步，经校验后在 `/tickets` 提供内存中的同一版票单；`/tickets.gpb` 仍供 `http-sync-*` 演练和 `hub-sync` 使用。

未配置设备 TLS 时，hub 的 C HTTP 服务在 8081 端口提供 `/status`、`/metrics` 和 `/tickets`。配置设备 TLS 后，8081 提供 `/status` 和 `/metrics`，但对 `GET /tickets` 返回 404；8444 端口通过 TLS 向持有场馆 CA 签发的闸机证书的客户端提供票单和其他接口。`GATEPOST_STATUS_HOSTS` 是允许的 Host 值列表，以逗号分隔；默认包含场馆名称和本机回环地址。`/tickets` 支持 `ETag`、`If-None-Match` 返回 304，以及单个开放式字节范围。闸机在启动时及此后每 20 秒获取票单，通过 `fsync` 和 `rename` 安装，并在重载时保留已用票状态。实验刚启动时，hub 可能还没开始应答，闸机第一轮取票会超时，记下 `event=ticket_fetch state=failed`；20 秒后的下一轮取票成功，记下 `state=recovered`。运行 `sh lab/http-status.sh` 检查请求校验。实验环境的闸机使用 `--hub 10.77.20.10:7000`，所以 `lab/compose.yaml` 在 hub 的 `GATEPOST_STATUS_HOSTS` 里，除默认名字外还加上 `10.77.20.10:8081`。实验环境启动后运行 `sh lab/http-sync-install.sh`：它从 gate1 通过 8444 上的 TLS 读取 hub 发出的 ETag，等待两台闸机都持有该 ETag，任何一台没有就以失败退出。

闸机取票开始失败，或连续失败期间原因或阶段发生变化时记录 `ticket_fetch` 日志；成功获取票单后记录 `state=recovered`。值班时结合 `http` 和 `curl` 字段判断：

| `reason` | 值班时检查什么 |
| --- | --- |
| `connect` | 检查 hub 的 DNS、地址、监听端口和网络可达性。 |
| `timeout` | 检查网络延迟及 hub 是否卡住。 |
| `tls_certificate` | 检查 hub 的证书链和 `hub.venue.lan` 名称。 |
| `tls_handshake` | 对照两端日志检查 TLS 版本和握手错误。 |
| `tls_config` | 检查闸机的 TLS 文件路径和证书配置。 |
| `connection` | 检查连接重置及两端日志。hub 拒绝闸机证书时，闸机记录 `reason=connection curl=56`，同时 hub 记录 `status_client state=handshake_failed reason=certificate_untrusted peer=<闸机地址>`；应对照查看。 |
| `http` | 根据 HTTP 状态码检查 hub 的票单接口。闸机记 `http=404` 时，通常是 hub 已启用设备 TLS，而这台闸机还在走 8081。 |
| `install` | 检查下载的票单、摘要和本地写入路径。 |
| `other` | 根据 curl 错误码调查未分类的传输错误。 |

`phase` 表示失败发生在哪一步：`setup` 是请求尚未发出就失败；`connect` 是未建立 TCP 连接；`tls` 是 TCP 已连接，但 TLS 握手未完成；`headers` 是连接已建立（用 TLS 时握手也已完成），但响应头没有收齐；在 TLS 1.3 下，`curl=56 reason=connection phase=headers` 也可能是 hub 在握手后拒绝了闸机证书，这时去看 hub 的 `tls_handshake ... reason=` 那一行。`body` 表示响应头已收齐，正文传输中断；若 `received` 小于 `expected`，说明正文收到 `received` 字节后就断了。`complete` 表示下载已结束，失败原因在 HTTP 状态或本地安装。`received` 是闸机收到的正文字节数，`expected` 来自 Content-Length；`expected=unknown` 表示没有收到有效的 Content-Length。

生产构建的 `GATEPOST_TICKETS_URL` 覆盖地址只接受 `https://` 和 `file://`。测试构建配置设备 TLS 时，若覆盖为 `http://` 地址，闸机启动时会记录 `event=ticket_source state=plaintext reason=url_override`。

## UDP 测量与离线放行

运行 `sh lab/udp-window.sh`，在 `tc netem` 延迟和丢包条件下测量 stop-and-wait 与八包窗口。测量用的 UDP datagram 携带闸机 ID，hub 分别跟踪各台闸机。产品中的扫描和离线报告使用带 frame 的 TCP 闸机协议。启动场馆环境后运行 `bash lab/offline-reports.sh`：脚本停止 hub、让两台闸机放行同一张票、重启 hub，并检查 `/status` 中的重复数量。它打印的 `ACCEPT` 取自每台闸机的整个容器日志，同一次实验里更早的扫描也会算进去，所以 `ACCEPT` 行数可以多于这次补报的条数。`GATEPOST_OFFLINE_FILE` 选择闸机的追加式日志；每台闸机应有独立且持久的可写路径。hub 的 `GATEPOST_REPORT_FILE` 位于场馆实验环境的持久 bind mount 上。如果闸机运行期间离线日志被截短或替换，闸机会记录 `offset_reset`，再从头上传，hub 会忽略已保存的报告。
