[English](SECURITY.md) | 简体中文

# 安全策略

## 支持版本

安全修复面向最新的 `1.0.x` 版本。开发版本不是部署版本。

## 报告方式

仓库发布后，请使用 `codexary/gatepost` 的 GitHub 私密漏洞报告；在此之前通过约定的私密渠道联系项目负责人。不要公开利用细节、私钥、个人数据或场馆网络地址。我们计划在两个工作日内确认报告，并在修复可用后协调披露。

## 部署边界

仓库包含合成票据和仅供测试的密钥生成工具。不要部署 `lab/tls/generated/`、`lab/tls/test-key.pem` 或本地测试密钥。票据签名私钥留在数据中心。通过经过认证的渠道配置 event 公钥、每台闸机的 HMAC 密钥和设备证书。

连接 hub 的生产闸机必须配置 `GATEPOST_PUBLIC_KEYS`、`GATEPOST_EVENT_ID`、每台闸机的 HMAC 密钥、受信任 CA、客户端证书和私钥。hub 核对 TLS 对端证书与设备 ID。数据中心同步使用带 hub 凭据的 HTTPS。`gated-test` 和 `gate-hub-test` 仅在本地集成测试中允许明文，不包含在软件包中。无 hub 的独立离线使用保留未签名兼容路径；部署时应使用连接 hub 的配置核对票据签发。

实验室 UDP 压测工具没有认证，不是运营报告渠道。按[软件包配置](docs/operations/packages.zh-CN.md)配置部署凭据和 systemd 访问限制。另见[票据签名](docs/security/ticket-signing.zh-CN.md)、[设备 TLS](docs/adr/0019-authenticate-devices-with-mutual-tls.zh-CN.md)和[证书续期手册](docs/runbooks/renew-device-certificate.zh-CN.md)。
