[English](packages.md) | 简体中文

# Debian 软件包与设备配置

发布构建为当前架构生成独立的 `gatepost-gated` 和 `gatepost-gate-hub` Debian 软件包。在仓库根目录执行：

```sh
./scripts/dev.sh build-image
./scripts/dev.sh test release
docker run --rm -v "$PWD:/src" -w /src gatepost-build:current sh -c 'cmake --install build/release --prefix /tmp/gatepost-stage && cpack --config build/release/CPackConfig.cmake -G DEB -B build/packages'
```

`cmake --install` 相对于指定前缀把程序放在 `usr/bin`，服务单元放在 `usr/lib/systemd/system`，启动脚本放在 `usr/lib/gatepost`，示例配置放在 `etc/gatepost`。CPack 将其打包为 `/usr/bin`、`/usr/lib/...` 和 `/etc/gatepost/...`。软件包脚本创建 `gatepost` 系统用户和组、持久状态目录及受限凭据目录。`/etc/gatepost` 下的配置标记为 Debian conffile。安装软件包不会自动启用或启动服务。

每台主机只安装所需的软件包。修改 `/etc/gatepost/gated.env` 或 `gate-hub.env` 及 hub 配置。将受信任 CA、证书链和私钥放在 `/etc/gatepost/credentials/`，仅允许 root 访问。hub 还从此目录加载 SMTP CA 和密码。服务单元通过 `LoadCredential=` 将这些 TLS 文件传入各自的私有凭据目录。闸机的 HMAC 密钥放在 `/etc/gatepost/mac-keys/gate/GATE_ID.hex`，hub 对应密钥放在 `/etc/gatepost/mac-keys/hub/GATE_ID.hex`，文件访问限制为服务组。将票据签名公钥放在 `GATEPOST_PUBLIC_KEYS` 指定的路径，将已签名票据放在 `/var/lib/gatepost/tickets.txt`。密钥名称和 gate ID 必须与设备证书中的 ID 一致。

将 hub 和所有闸机的 `GATEPOST_TLS_SERVER_NAME` 设为同一个名称，并确保它出现在 hub 证书 subjectAltName 的 DNS 名称中。闸机在 7000 端口用它发送 SNI 并验证证书，在 8444 端口用它构造默认 HTTPS 取票地址；`GATEPOST_HUB` 则指定实际连接地址。hub 的 TLS 取票服务只接受这个名称作为 HTTP Host 标头，可带 `:8444`。两端未设置时都默认使用 `hub.venue.lan`。DNS 主机名无效时，任一程序都会拒绝启动并记录 `event=startup state=failed reason=invalid_tls_server_name`。`GATEPOST_STATUS_HOSTS` 仅控制 8081 端口的明文服务。

闸机单元默认使用 `/dev/ttyACM0` 和 `/dev/gpiochip0`；按硬件修改环境文件，并授予 `gatepost` 用户所需的设备访问权限。在目标系统上运行 `systemd-analyze verify /usr/lib/systemd/system/gated.service /usr/lib/systemd/system/gate-hub.service`，再启用相应服务。服务单元设置 `NoNewPrivileges`、`ProtectSystem=strict`、`ProtectHome`、`PrivateTmp`、内核和 cgroup 保护，以及可写状态目录。journal 和持久入场记录的界限参见[日志兼容性](logging.zh-CN.md)。`lab/keys.sh` 生成的测试密钥只供本地实验使用。
