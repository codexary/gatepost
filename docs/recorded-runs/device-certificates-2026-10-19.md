# Device certificates, 2026-10-19

- Run by: Yuki Tanaka
- Commit: `5575c1464025687db601ea9f38cb6e85378405b9` (`feat(lab): issue test device certificates from a private CA`)
- Commands, from the repository root: `sh lab/keys.sh`, then `docker run --rm -v "$(pwd):/src" -w /src gatepost-build:current openssl x509 -in lab/keys/generated/tls/hub/chain.pem -noout -ext extendedKeyUsage,subjectAltName`, then the same `openssl x509` command for `gate1/chain.pem` and `dc/chain.pem`
- Output: Files written by `sh lab/keys.sh`, then the extended key usage and subject alternative name of the hub, gate1 and data-centre certificates.

The output lines are shown as printed.
输出各行照原样列出。

```text
lab/keys/generated/signing-public.hex
lab/keys/generated/signing-secret.hex
lab/keys/generated/tickets-public.txt
lab/keys/generated/tickets.txt
lab/keys/generated/hub/gate1.hex
lab/keys/generated/gate/gate1.hex
lab/keys/generated/hub/gate2.hex
lab/keys/generated/gate/gate2.hex
lab/keys/generated/tls/offline/root.key
lab/keys/generated/tls/offline/root.crt
lab/keys/generated/tls/issuer/venue.key
lab/keys/generated/tls/issuer/venue.crt
lab/keys/generated/tls/hub/key.pem
lab/keys/generated/tls/hub/chain.pem
lab/keys/generated/tls/hub/ca.pem
lab/keys/generated/tls/gate1/key.pem
lab/keys/generated/tls/gate1/chain.pem
lab/keys/generated/tls/gate1/ca.pem
lab/keys/generated/tls/gate2/key.pem
lab/keys/generated/tls/gate2/chain.pem
lab/keys/generated/tls/gate2/ca.pem
lab/keys/generated/tls/dc/key.pem
lab/keys/generated/tls/dc/chain.pem
lab/keys/generated/tls/dc/ca.pem
lab/keys/generated/tls/dc2/key.pem
lab/keys/generated/tls/dc2/chain.pem
lab/keys/generated/tls/dc2/ca.pem
X509v3 Extended Key Usage: 
    TLS Web Server Authentication, TLS Web Client Authentication
X509v3 Subject Alternative Name: 
    DNS:hub.venue.lan, URI:urn:elsworne:gatepost:hub:hub01
X509v3 Extended Key Usage: 
    TLS Web Client Authentication
X509v3 Subject Alternative Name: 
    URI:urn:elsworne:gatepost:gate:gate1
X509v3 Extended Key Usage: 
    TLS Web Server Authentication
X509v3 Subject Alternative Name: 
    DNS:api.elsworne.example, URI:urn:elsworne:gatepost:dc:dc01
```
