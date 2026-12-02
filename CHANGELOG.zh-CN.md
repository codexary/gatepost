[English](CHANGELOG.md) | 简体中文

# 更新记录

## 未发布

### 修复

- hub 和闸机现在共用 `GATEPOST_TLS_SERVER_NAME`，其值必须与 hub 证书中的 DNS 名称一致。闸机用它进行 hub RPC 握手和默认 HTTPS 取票；hub 的 TLS 取票服务只接受这个名称。两端启动时都会校验名称，未设置时默认使用 `hub.venue.lan`。`GATEPOST_STATUS_HOSTS` 仍只用于明文状态请求。
- 未设置 `GATEPOST_GRAFANA_ADMIN_PASSWORD` 时，`lab/monitoring-check.sh` 不再报"a monitored gate has not installed its ticket list"而失败。原来等待各闸机装好票单时，`docker compose exec` 带上了要求密码的 `lab/monitoring.yaml`，而检查要到这一步之后才生成临时密码；现在等待只用场馆的 compose 文件。
- hub 拒绝闸机证书时，闸机现在总能报出拒绝：链路记录 `event=hub_link ... reason=rejected_by_peer`，取票记录 `curl=56 reason=connection`。在 TLS 1.3 下，hub 可能在闸机最后几条握手消息还没读完时就关闭连接，关闭因此变成了连接重置；闸机如果在读到告警之前收到重置，链路会记成 `reason=timeout`，取票会记成 `curl=55`。现在握手失败后，hub 先关闭发送方向，读掉客户端仍在发送的数据，最多等 500 毫秒，再关闭连接。

### 安全

- 构建镜像和实验室镜像改为从 2026-12-01 的 Debian 快照安装软件包。2026-10-30 的快照早于之后的 bookworm 安全更新，缺少 apt、PAM、zlib、zstd 和内核头文件等包的修复，发布时的镜像扫描因此报出 256 个高危、4 个严重漏洞而失败，这些漏洞都已有修复版本。

### 已知问题

- `--hub` 写主机名时，闸机在扫描循环里通过 libcurl 下载票单，主机名由 libcurl 解析。DNS 服务器不应答时，这次下载会超过 300 毫秒的期限，一直等到系统解析器放弃（两个不应答的名字服务器约 20 秒），期间扫描都在等；每 20 秒一次的重新下载还会再等一遍，停止闸机也要等。请给 `--hub` 配 IP 地址。同样的环境下 `hub_integration` 和 `hub_link_logs` 会超时。
- 在 Linux 的 Docker Engine 上，容器在 `build/` 和 `lab/runtime/` 下写出的文件属于 root，之后在宿主上往这里写文件的脚本会因 `Permission denied` 失败。先运行 `sudo chown -R "$USER" build lab/runtime` 再重试。

## 1.0.0 - 2026-11-02

- 在同一个 `gated` daemon 中整合本地扫描、hub 入场决定、离线日志和报告，以及票据列表的原子安装。
- 闸机在联系 hub 前验证 Ed25519 签名的 event 门票；扫描和离线报告使用每台闸机独立的 HMAC。
- 将 TLS 1.3 双向认证放入 C hub 与 gate 客户端；gate 证书设备 ID 必须与其声明的 ID 一致。hub 到数据中心的同步使用带客户端证书的 HTTPS。
- 重现北入口 PMTU 故障，并确认真实闸机在修复后安装了 ETag 和哈希匹配的新列表。
- 增加预配置的「Venue entrance」看板，展示扫描流量、拒绝情况、p50/p95/p99 决策延迟、闸机心跳、票单确认后经过的秒数，以及数据中心同步次数。
- 增加独立的 Debian 软件包、加固的 systemd 单元、发布 SBOM 及固定版本的 Trivy 镜像扫描。构建和实验镜像的第三方基础镜像均固定 digest。

合成票据和实验室签发的密钥仍只是测试数据。参见[安全策略](SECURITY.zh-CN.md)、[软件包配置](docs/operations/packages.zh-CN.md)和[日志兼容性](docs/operations/logging.zh-CN.md)。
