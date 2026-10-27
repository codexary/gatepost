[English](renew-device-certificate.md) | 简体中文

# 续签设备证书

以下步骤以现有场馆实验环境为准。未特别说明时，在仓库根目录执行命令；进入容器后则在 `/tls` 下操作。每个服务只把自己的 `lab/keys/generated/tls/<service>/` 挂载到 `/etc/gatepost/tls`。实验中的场馆中间 CA 私钥位于 `issuer/venue.key`，不会挂载到任何服务。真实场馆也不得把这把私钥放在设备上；[ADR 0018](../adr/0018-sign-tickets-and-authenticate-gates.zh-CN.md)没有进一步规定存放位置。

## 1. 发现证书问题

要提前检查证书，在 TLS 目录运行 `openssl x509 -in <device>/chain.pem -noout -enddate -checkend 604800`；查看输出的 `notAfter=<date>`，退出码为 1 表示证书将在七天内到期。实验脚本 `sh lab/keys.sh` 遇到七天内到期的现有证书集会拒绝继续运行。目前没有定时检查。程序运行期间证书过期，要等到连接尝试失败才会发现。程序启动时，若自己的证书已过期或尚未生效，只记一次 `level=ERROR event=tls_certificate state=expired` 或 `level=ERROR event=tls_certificate state=not_yet_valid`，之后仍继续运行。

若过期的是 **hub 证书**，每台闸机会记录 `level=WARN event=hub_link gate=gate1 state=offline reason=certificate_expired` 和 `level=WARN event=ticket_fetch state=failed http=0 curl=60 reason=tls_certificate phase=tls received=0 expected=unknown`（其他闸机换成自己的编号）。hub 自身记录 `level=ERROR event=tls_certificate state=expired`、`level=WARN event=tls_handshake state=failed reason=rejected_by_peer peer=10.77.10.11`、`level=WARN event=status_client state=handshake_failed reason=rejected_by_peer peer=10.77.10.11`（后两类每台闸机各一条），还有 `level=ERROR event=dc_sync state=failed reason=connection`。

若过期的是 **gate1 证书**，hub 记录 `level=WARN event=tls_handshake state=failed reason=certificate_expired peer=10.77.10.11` 和 `level=WARN event=status_client state=handshake_failed reason=certificate_expired peer=10.77.10.11`。gate1 记录 `level=ERROR event=tls_certificate state=expired`、`level=WARN event=hub_link gate=gate1 state=offline reason=rejected_by_peer` 和 `level=WARN event=ticket_fetch state=failed http=0 curl=56 reason=connection phase=headers received=0 expected=unknown`。在 TLS 1.3 下，hub 拒绝闸机证书后，闸机要到握手后的首次请求才得知，也就是下一次扫码或链路检查，所以取票失败行显示 `phase=headers`，而不是 `tls`。

判断哪边证书过期，就看哪边记了 `certificate_expired`：记这条原因的一方拒绝了对端证书。同一个对端的失败日志，在原因变化或这个对端握手成功一次之前只记一次，但反复握手失败仍会使 `gatepost_tls_handshake_failures_total{listener="gate",reason="<reason>"} <n>` 和 `listener="status"` 对应计数持续增加；见[运维指标](../operations/metrics.zh-CN.md)。链路中断期间，闸机仍可离线验票放行。

## 2. 只续签一台设备

以下以实验中的 gate1 为例。从仓库根目录进入构建镜像；其中装有 OpenSSL 3.0。本节和第 3 节随后列出的命令都在容器的 `/tls` 目录执行。先把新文件放进 `renew/`，验证通过后再替换服务所用文件。第一条命令先查场馆中间 CA 自己还剩多久：新证书有效期 90 天，中间 CA 若更早到期（退出码为 1，输出 `Certificate will expire`），整条链会在新证书之前失效，而 `openssl verify` 眼下照样显示 OK。遇到这种情况就停下：实验里改用 `sh lab/keys.sh --rotate`，场馆里先换中间 CA。

```sh
docker run --rm -it --user "$(id -u):$(id -g)" -v "$PWD/lab/keys/generated/tls:/tls" -w /tls gatepost-build:current sh
```

```sh
openssl x509 -in issuer/venue.crt -noout -enddate -checkend 7776000
umask 077
mkdir renew
openssl genpkey -algorithm ED25519 -out renew/gate1.key
chmod 600 renew/gate1.key
openssl req -new -key renew/gate1.key -out renew/gate1.csr -subj '/CN=Gatepost TEST ONLY gate1'
cat > renew/gate1.ext <<'EXT'
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature
extendedKeyUsage=clientAuth
subjectAltName=URI:urn:elsworne:gatepost:gate:gate1
subjectKeyIdentifier=hash
authorityKeyIdentifier=keyid,issuer
EXT
openssl x509 -req -in renew/gate1.csr -CA issuer/venue.crt -CAkey issuer/venue.key -set_serial 0x$(openssl rand -hex 16) -days 90 -extfile renew/gate1.ext -out renew/gate1.crt
cat renew/gate1.crt issuer/venue.crt > renew/chain.pem
```

`chain.pem` 必须先放新设备证书，再放 `issuer/venue.crt`；`gate1/ca.pem` 保持原样。`lab/device-certs.sh` 给初次签发的五张设备证书固定使用序列号 1 至 5。续签时改用随机的 128 位序列号，避免复用该中间 CA 已签发的序列号。续签 gate2 时，把文件名、主体和 URI 中的 `gate1` 改为 `gate2`。续签 hub 时，文件名和主体改为 `hub`，扩展文件写 `extendedKeyUsage=serverAuth,clientAuth` 和 `subjectAltName=DNS:hub.venue.lan,URI:urn:elsworne:gatepost:hub:hub01`，并采用下节的主机名验证。

实验还可以从仓库根目录运行 `sh lab/keys.sh --rotate`，一次重新签发整套 TLS 证书，并更换票据签名密钥、两台闸机的 MAC 密钥和票单。走这条路之前先停止实验，完成后重新创建所有容器；不要在单台设备续签流程中间执行它。

## 3. 安装前检查

仍在 `/tls` 中，先以现有根证书验证新证书，再对照新旧证书的到期日、URI 和 EKU，并核对私钥与证书的公钥。续签 hub 时，在 `openssl verify` 命令中加上 `-verify_hostname hub.venue.lan`。

```sh
openssl verify -CAfile gate1/ca.pem -untrusted issuer/venue.crt renew/gate1.crt
openssl x509 -in renew/gate1.crt -noout -enddate -ext subjectAltName,extendedKeyUsage
openssl x509 -in gate1/chain.pem -noout -ext subjectAltName,extendedKeyUsage
openssl pkey -in renew/gate1.key -pubout > renew/key.pub
openssl x509 -in renew/gate1.crt -noout -pubkey > renew/cert.pub
cmp renew/key.pub renew/cert.pub
```

只有验证成功，且 URI 和 EKU 与原有设备角色一致，才能执行备份和安装命令。`ca.pem` 不动。

```sh
cp gate1/chain.pem gate1/chain.pem.old
cp gate1/key.pem gate1/key.pem.old
mv renew/chain.pem gate1/chain.pem
mv renew/gate1.key gate1/key.pem
chmod 600 gate1/key.pem
exit
```

## 4. 重启并确认恢复

回到仓库根目录重启续签的程序；证书只在启动时读取，不支持重新加载。查看 gate1 重启后的新日志，确认没有 `tls_certificate` 记录。然后扫一张实验启动以来没用过的票。下面的命令取 `lab/keys/generated/tickets.txt` 的第 100 行，实验脚本都不会用到这一行。gate1 应当记录 `level=INFO event=hub_link gate=gate1 state=online`。如果这张票已经扫过，比如断线期间离线放行过，hub 会以 `result=REJECT reason=hub_rejected` 拒绝；这同样说明 hub 已经应答。闸机重启后会在启动时下载票单，下载成功不记日志。`level=INFO event=ticket_fetch state=recovered` 只出现在一直运行的闸机上，换 hub 证书后看到的就是这种情况：每台闸机各记一行，hub 记 `level=INFO event=dc_sync state=available`。

```sh
since=$(date -u +%Y-%m-%dT%H:%M:%SZ)
docker compose -f lab/compose.yaml restart gate1
ticket=$(sed -n '100p' lab/keys/generated/tickets.txt)
test -n "$ticket"
docker compose -f lab/compose.yaml exec -T gate1 sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$ticket"
docker compose -f lab/compose.yaml logs --no-log-prefix --since "$since" gate1
docker compose -f lab/compose.yaml exec -T hub curl -fsS -H 'Host: hub.venue.lan' http://10.77.20.10:8081/metrics | grep '^gatepost_tls_handshake_failures_total'
sleep 30
docker compose -f lab/compose.yaml exec -T hub curl -fsS -H 'Host: hub.venue.lan' http://10.77.20.10:8081/metrics | grep '^gatepost_tls_handshake_failures_total'
```

对比间隔约 30 秒的两次指标读取，相关握手失败计数应停止增加。读取方式与 `lab/metrics-verify.sh` 一样，都是在 hub 容器内访问 `/metrics`。设备恢复后，从仓库根目录再次进入构建镜像，然后在 `/tls` 清理旧文件和临时目录：

```sh
docker run --rm -it --user "$(id -u):$(id -g)" -v "$PWD/lab/keys/generated/tls:/tls" -w /tls gatepost-build:current sh
```

```sh
rm gate1/chain.pem.old gate1/key.pem.old
rm -r renew
exit
```

## 5. 未恢复时

检查时钟、证书链顺序、SAN、EKU，以及私钥是否与证书匹配。必要时放回 `gate1/chain.pem.old` 和 `gate1/key.pem.old`，再重启 gate1。不要关闭证书验证。
