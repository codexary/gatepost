[English](0019-authenticate-devices-with-mutual-tls.md) | 简体中文

# ADR 0019：用双向 TLS 认证设备

- 状态：已接受
- 日期：2026-10-23
- 决策者：Ingrid Larsen、Ben Carter、Mateo Rossi
- 被咨询人：Aisha Rahman（安全审查、第二次 `HELLO` 的问题）、Wang Hao（数据中心客户端证书与同步主机）、Yuki Tanaka（私有 CA 与实验环境配置）、Fatima Zahra（续签操作手册审阅）

## 背景

ADR 0018 留下设备传输与身份认证的问题。10 月 19 日周一，Noah Williams 的 `test(lab): show that ticket lists and gate frames cross the venue network in the clear` 证实：8081 上能读到整份已签名票单，7000 上能看见闸机帧的明文。Yuki Tanaka 与 Aisha Rahman 一起设计私有 CA，并在 `feat(lab): issue test device certificates from a private CA` 中加入实验用证书；Ben Carter 的 `feat(gate-hub): accept device certificates on the gate port` 要求闸机端口验证证书。

10 月 20 日周二，Mateo Rossi 通过 `feat(gated): connect to the hub over TLS with the gate's certificate` 让闸机携证书连接 hub，接着在 `fix(gated): send hub requests without Nagle delays and close TLS with close_notify` 调整请求发送与关闭，再以 `feat(gated): download ticket lists over HTTPS once TLS is configured` 改用 HTTPS 拉票单。Ben 的 `feat(gate-hub): serve ticket lists over TLS on port 8444` 开设 TLS 状态端口，`fix(gate-hub): stop issuing unused session tickets on the gate port and close TLS cleanly` 停发无人使用的会话票据，`fix(gate-hub): serve ticket lists only over TLS once device certificates are configured` 则把票单限定在 TLS 端口。Noah 在 `feat(lab): run the gate port on device certificates` 中接好实验环境。Wang Hao 与 Ben 在 `feat(security): require the hub's client certificate for data-centre sync` 中，给原有的数据中心来源地址规则再加上 hub 客户端证书。

10 月 21 日周三，Yuki 的 `feat(security): require device certificates outside test builds` 让正式程序必须配置凭据，并让每项服务只挂载自己的凭据。Noah 的 `test(lab): check device identity across the venue` 核对了各设备身份，以及启用 TLS 前后的套接字交换。

10 月 22 日周四，Noah 用 `test(gate-hub): show that silent connections on the gate port hold every worker` 找到静默连接占满 8 个 worker 的问题；Ben 在 `fix(gate-hub): put deadlines on gate-port handshakes, reads and writes` 中给握手、读取和写入加了期限。Aisha 问第二次 `HELLO` 能否改掉连接所代表的闸机。Ben 先在 `test(gate-hub): show that a second HELLO renames the connection's gate` 中复现，再用 `fix(gate-hub): check every HELLO against the device certificate` 核对每次 `HELLO`。Wang Hao 的 `fix(gate-hub): sync from the host the data-centre probe checks` 让同步使用探测所检查的主机。Noah 的 `test(gated): expect the certificate reason when the hub's certificate has expired` 发现闸机只报 `reason=tls_handshake`；Mateo 与 Ben 在 `fix(security): log why device TLS handshakes fail` 中加入证书原因和启动时的有效期检查。

10 月 23 日周五，Ben 的 `feat(lab): refuse device certificates that are about to expire` 让 `keys.sh` 拒绝保留七天内到期的证书集。演练续签时，Ben 又发现：闸机证书过期后，闸机报的是 `reason=timeout`，因为 TLS 1.3 下 hub 的拒绝会在握手后才送到。Mateo 通过 `fix(gated): name the hub's rejection when it arrives after the handshake` 修正首次请求的诊断。Ben 写了 `docs(runbook): renew a device certificate`，由 Fatima 审阅。Ingrid、Ben 和 Mateo 接受本决定。

## 决定

1. 使用私有 CA：根密钥离线保存，经场馆中间 CA 签发设备叶证书；扩展密钥用途按角色区分，闸机的 URI SAN 标明其闸机 ID。
2. hub 的 7000 闸机端口只运行 TLS 1.3。它必须验证闸机证书，从证书取得闸机 ID，并核对首次及以后每次 `HELLO`。闸机出示自己的证书，按固定名称 `hub.venue.lan` 验证 hub。
3. 配置设备证书后，票单只经 8444 上的双向 TLS 提供；8081 继续提供 `/status` 和 `/metrics`，但对 `/tickets` 返回 404。hub 在 8443 向数据中心出示自己的证书，同时保留原有来源地址规则。
4. 正式版 `gate-hub` 和带 `--hub` 的 `gated` 缺少 TLS 凭据就拒绝启动。独立构建的 `-test` 目标仍可用明文。实验环境中，每项服务只挂载自己的证书、私钥及信任锚。
5. 闸机端口每条连接的握手限时 1000 ms，每次请求限时 10000 ms，每次回复限时 1000 ms。
6. 在闸机链路与 hub 监听端记录 TLS 失败原因。同一监听端对同一对端 IPv4 和原因只记一次，直到原因变化或该对端握手成功；`gatepost_tls_handshake_failures_total` 仍计入每次失败。自身证书已过期或尚未生效时，启动阶段记录 `tls_certificate`，程序继续运行。
7. 按操作手册续签，重启对应程序使新证书生效。实验环境的 `keys.sh` 会拒绝保留任一证书在七天内到期的整套证书。

## 考虑过的方案

- 只保留 [ADR 0017](0017-add-a-backup-exit.zh-CN.md) 定下的数据中心来源地址白名单：数据中心仍使用它，但地址不能证明是哪台设备。`feat(security): require the hub's client certificate for data-centre sync` 在此基础上加入 hub 证书。
- 缺少凭据时退回明文：实验环境迁移期间曾允许；`feat(security): require device certificates outside test builds` 随后让正式版拒绝这样启动。
- 恢复 TLS 会话：没有采用。闸机关闭会话缓存，每次 RPC 都完整握手；`fix(gate-hub): stop issuing unused session tickets on the gate port and close TLS cleanly` 让 hub 停发闸机从未使用的会话票据。场馆实验刚切到设备 TLS 时，一条连接从 SYN 到关闭要 42 ms。调整闸机请求与 hub 票据后，五次链路检查连接的结果为：

  | 连接 | 从 SYN 到最后一个包（ms） |
  |---|---:|
  | 1 | 1.8 |
  | 2 | 6.3 |
  | 3 | 5.9 |
  | 4 | 2.5 |
  | 5 | 4.6 |

  数据来自同一主机上的场馆实验环境（Docker 跑在 Ubuntu 24.04 aarch64 虚拟机中，6 个 CPU、12 GB 内存，内核 `6.8.0-151-generic`），不是场馆硬件实测。
- 每次握手失败都写日志：`fix(security): log why device TLS handshakes fail` 选择按对端和原因各记一条。hub 证书过期时，两台闸机曾造成每秒约两条日志；计数器仍保留失败总数。

## 后果与已知限制

1. 系统没有检查 CRL 或 OCSP。证书被盗后，在过期前仍可使用。
2. 没有定时检查有效期。实验环境的 `keys.sh` 检查保留的证书是否在七天内到期；各程序只在启动时检查自己的证书，记录 `tls_certificate state=expired|not_yet_valid` 后继续运行。运行期间证书过期，只会在连接失败时显现。数据中心拒绝过期的 hub 证书时，curl 只给出代码 56，因此 `dc_sync` 只能报 `reason=connection`。
3. 期限约束的是闸机端口连接的每一步：握手 1 s，等每个请求 10 s，发每个回复 1 s。连接的总时长、每台闸机的连接数和每个来源地址的连接数都没有上限。没有证书的主机每条连接最多占用 worker 1 s，但不断新开连接，仍能让全部 8 个 worker 一直忙着。持有某台闸机证书和私钥的主机，只要每 10 s 内发一个请求，就能一直占着一个 worker；`HELLO`、`CONFIG` 和 `LOOKUP` 都不需要 MAC，有证书和私钥就够了（见第 4 条），开 8 条这样的连接就能占满整个池。测试只验证固定 8 条静默连接会在期限加余量内释放 worker，没有测试连续重连。
4. 持有某台闸机证书和私钥的人，能以该闸机身份完成 TLS，发送 `HELLO` 与 `CONFIG`，让 hub 认为它在线，也能发不需要 MAC 的 `LOOKUP`，只要不停地发，就能一直占着一个 worker（见第 3 条）；每次 `HELLO` 仍须与证书一致。hub 配置闸机 MAC 后，扫描和离线报告还需要该闸机的 MAC 密钥：没有 MAC 的扫描以 `reason=mac_missing` 拒绝，MAC 不对的以 `reason=mac_invalid` 拒绝。闸机上的证书、私钥和 MAC 密钥存放在同一设备，设备被攻破时通常会一起泄露。
5. 与 ADR 0018 一样，闸机 MAC 密钥没有密钥 ID；要轮换，仍须同时更换 hub 与闸机上的密钥。
6. hub 仍不复核票据签名和活动，继续依赖闸机检查，见 ADR 0018。
7. hub 按对端 IPv4 合并失败日志。同一 NAT 地址后的闸机，每种原因共用一条日志，但计数器逐次累加。若某个监听端同时有超过 64 个失败对端，表会淘汰旧记录，重复失败可能再次写日志；hub 按闸机统计的指标同样按 64 台闸机设计。
8. 在 TLS 1.3 下，hub 拒绝闸机证书后，闸机到握手后的首次请求才会知道，即下一次扫描或链路检查。在此之前，闸机侧没有拒绝诊断。
9. 无论 `--hub` 给出什么地址，闸机都按 `hub.venue.lan` 验证 hub。场馆中间 CA 不得把这个名称签发给其他服务；叶证书的 EKU 按角色区分。
10. 续签后必须重启；程序没有证书热加载。
