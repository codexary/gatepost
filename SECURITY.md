English | [简体中文](SECURITY.zh-CN.md)

# Security policy

## Supported versions

Security fixes target the latest `1.0.x` release. Development versions are not deployment releases.

## Reporting

When this repository is published, use GitHub private vulnerability reporting for `codexary/gatepost`. Until then, contact the project owner through the agreed private channel. Do not publish exploit details, private keys, personal data or venue network addresses. We aim to acknowledge a report within two business days and coordinate disclosure after a fix is available.

## Deployment boundaries

The repository contains synthetic tickets and test-only key generation. Do not deploy `lab/tls/generated/`, `lab/tls/test-key.pem`, or keys generated for local tests. Keep the ticket-signing private key at the data centre. Provision public event keys, per-gate HMAC keys and device certificates through an authenticated channel.

A hub-connected production gate requires `GATEPOST_PUBLIC_KEYS`, `GATEPOST_EVENT_ID`, per-gate HMAC keys, CA trust, a client certificate and its private key. The hub checks the TLS peer certificate and device ID. The data-centre sync uses HTTPS with hub credentials. `gated-test` and `gate-hub-test` permit plaintext only for local integration tests and are not packaged. Standalone offline use without a hub retains an unsigned compatibility path; deploy a hub-connected configuration for ticket issuance checks.

The lab's UDP load generator is unauthenticated and is not an operational report channel. Configure deployment credentials and systemd access restrictions as in [package setup](docs/operations/packages.md). See [ticket signing](docs/security/ticket-signing.md), [device TLS](docs/adr/0019-authenticate-devices-with-mutual-tls.md), and the [certificate renewal runbook](docs/runbooks/renew-device-certificate.md).
