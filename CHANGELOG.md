English | [简体中文](CHANGELOG.zh-CN.md)

# Changelog

## Unreleased

### Fixed

- `lab/monitoring-check.sh` no longer fails with "a monitored gate has not installed its ticket list" when `GATEPOST_GRAFANA_ADMIN_PASSWORD` is unset. The wait for each gate's ticket list ran `docker compose exec` through `lab/monitoring.yaml`, which requires the password, before the check generated its temporary one; it now uses the venue compose file only.

## 1.0.0 - 2026-11-02

- Integrated local scanning, hub admission, offline journals and reports, and atomic ticket-list installation in one `gated` daemon.
- Verified Ed25519-signed event tickets on the gate before hub contact, with a per-gate HMAC on scans and offline reports.
- Moved TLS 1.3 mutual authentication into the C hub and gate clients; the gate certificate device ID must match its claimed ID. Hub-to-data-centre sync uses HTTPS with a client certificate.
- Reproduced the north-entrance PMTU fault and confirmed that a real gate installs the repaired list with a matching ETag and hash.
- Added a provisioned Venue entrance dashboard for scan traffic, rejections, p50/p95/p99 decision latency, gate heartbeats, seconds since ticket-list confirmation, and data-centre sync runs.
- Added separate Debian packages, hardened systemd units, release SBOM generation and pinned Trivy image scans. The build and lab images use digest-pinned third-party bases.

Synthetic tickets and lab-issued keys remain test fixtures. See [security policy](SECURITY.md), [package setup](docs/operations/packages.md), and [logging compatibility](docs/operations/logging.md).
