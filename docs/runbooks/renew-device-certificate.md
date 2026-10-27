English | [简体中文](renew-device-certificate.zh-CN.md)

# Renew a device certificate

This procedure follows the current venue lab. Run shell commands from the repository root unless a step says to use the `/tls` shell. The lab mounts only `lab/keys/generated/tls/<service>/` at `/etc/gatepost/tls` for each service. Its intermediate private key is `issuer/venue.key`, which is never mounted into a service. At a venue, that key must not be on any device; [ADR 0018](../adr/0018-sign-tickets-and-authenticate-gates.md) specifies nothing further about its location.

## 1. Find the failure

Check a device certificate ahead of time with `openssl x509 -in <device>/chain.pem -noout -enddate -checkend 604800` from the TLS directory. Read its `notAfter=<date>` value; exit status 1 means it expires within seven days. In the lab, `sh lab/keys.sh` refuses a retained set containing a certificate that expires within seven days. Nothing runs this check on a schedule. If a certificate expires while a program is running, the failure appears only when a connection is attempted. At startup, each program logs `level=ERROR event=tls_certificate state=expired` or `level=ERROR event=tls_certificate state=not_yet_valid` once, then keeps running.

For an expired **hub** certificate, each gate reports `level=WARN event=hub_link gate=gate1 state=offline reason=certificate_expired` and `level=WARN event=ticket_fetch state=failed http=0 curl=60 reason=tls_certificate phase=tls received=0 expected=unknown` (substitute its gate ID). The hub reports `level=ERROR event=tls_certificate state=expired`, `level=WARN event=tls_handshake state=failed reason=rejected_by_peer peer=10.77.10.11` and `level=WARN event=status_client state=handshake_failed reason=rejected_by_peer peer=10.77.10.11` (one of each per gate), plus `level=ERROR event=dc_sync state=failed reason=connection`.

For an expired **gate1** certificate, the hub reports `level=WARN event=tls_handshake state=failed reason=certificate_expired peer=10.77.10.11` and `level=WARN event=status_client state=handshake_failed reason=certificate_expired peer=10.77.10.11`. Gate1 reports `level=ERROR event=tls_certificate state=expired`, `level=WARN event=hub_link gate=gate1 state=offline reason=rejected_by_peer` and `level=WARN event=ticket_fetch state=failed http=0 curl=56 reason=connection phase=headers received=0 expected=unknown`. With TLS 1.3, a gate whose certificate the hub rejects learns this only on its first request after the handshake: the next scan or link check. That is why its ticket_fetch line shows `phase=headers`, not `phase=tls`.

The side logging `certificate_expired` rejected the other side's certificate. Each failure log line appears once per peer until the reason changes or a handshake from that peer succeeds, while `gatepost_tls_handshake_failures_total{listener="gate",reason="<reason>"} <n>` and the `listener="status"` series keep rising on repeated failures. See [operations metrics](../operations/metrics.md). Gates continue admitting tickets offline while the link is down.

## 2. Renew one device

For gate1 in the lab, enter the build image from the repository root. It contains OpenSSL 3.0. Run the remaining commands in this section and section 3 inside the resulting `/tls` shell. The new files go in `renew/` so the mounted service files stay in place until verification. The first command checks the venue intermediate itself: a new leaf is valid for 90 days, so if the intermediate expires sooner (exit status 1, `Certificate will expire`) the chain would fail before the leaf does, although `openssl verify` still says OK today. Stop there; in the lab use `sh lab/keys.sh --rotate` instead, and at a venue renew the intermediate first.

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

The chain is the new leaf followed by `issuer/venue.crt`; leave `gate1/ca.pem` in place. `lab/device-certs.sh` assigns fixed serials 1–5 to the original leaves. A renewed leaf uses a random 128-bit serial so it does not reuse one issued by this intermediate. For gate2, use `gate2` in the filenames, subject and URI. For the hub, use `hub` in the filenames and subject, set `extendedKeyUsage=serverAuth,clientAuth` and `subjectAltName=DNS:hub.venue.lan,URI:urn:elsworne:gatepost:hub:hub01`, and use the hub verification below.

The lab's alternative is `sh lab/keys.sh --rotate` from the repository root: it issues a whole new TLS set and also replaces the ticket signing key, both gates' MAC keys and the tickets. Stop the lab first and recreate every container afterwards. This is an alternative to the single-device steps, not a command to run during them.

## 3. Check before installing

Still in `/tls`, verify the new leaf against the existing trust anchor, inspect its expiry, URI and EKU beside the old certificate, and compare the public keys. For a hub renewal, add `-verify_hostname hub.venue.lan` to the `openssl verify` command.

```sh
openssl verify -CAfile gate1/ca.pem -untrusted issuer/venue.crt renew/gate1.crt
openssl x509 -in renew/gate1.crt -noout -enddate -ext subjectAltName,extendedKeyUsage
openssl x509 -in gate1/chain.pem -noout -ext subjectAltName,extendedKeyUsage
openssl pkey -in renew/gate1.key -pubout > renew/key.pub
openssl x509 -in renew/gate1.crt -noout -pubkey > renew/cert.pub
cmp renew/key.pub renew/cert.pub
```

Proceed with the installation only if verification succeeds and the URI and EKU match the old role. `ca.pem` is unchanged.

```sh
cp gate1/chain.pem gate1/chain.pem.old
cp gate1/key.pem gate1/key.pem.old
mv renew/chain.pem gate1/chain.pem
mv renew/gate1.key gate1/key.pem
chmod 600 gate1/key.pem
exit
```

## 4. Apply and check

Back at the repository root, restart the renewed program; certificates are read at startup and there is no reload. Inspect gate1's new logs after the restart: there should be no `tls_certificate` line. Then scan a ticket that has not been used since the lab started; the commands take line 100 of `lab/keys/generated/tickets.txt`, which no lab script scans. Gate1 should report `level=INFO event=hub_link gate=gate1 state=online`. A ticket that was already scanned, for example offline while the link was down, is refused with `result=REJECT reason=hub_rejected`; that also shows the hub answered. A restarted gate downloads its ticket list at startup and logs nothing about it when the download works. `level=INFO event=ticket_fetch state=recovered` appears only on gates that kept running, which is what you see after renewing the hub: every gate logs it, and the hub logs `level=INFO event=dc_sync state=available`.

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

Compare the two metric reads: the relevant failure counter must stop rising. `/metrics` is read from inside the hub container as in `lab/metrics-verify.sh`. Once the device is back, remove the saved files and temporary directory. Re-enter the build image from the repository root before running this cleanup in `/tls`:

```sh
docker run --rm -it --user "$(id -u):$(id -g)" -v "$PWD/lab/keys/generated/tls:/tls" -w /tls gatepost-build:current sh
```

```sh
rm gate1/chain.pem.old gate1/key.pem.old
rm -r renew
exit
```

## 5. If it does not recover

Check the clock, chain order, SAN, EKU and key-to-certificate match. If needed, put `gate1/chain.pem.old` and `gate1/key.pem.old` back in place and restart gate1. Never disable certificate verification.
