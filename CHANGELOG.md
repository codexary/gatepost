English | [简体中文](CHANGELOG.zh-CN.md)

# Changelog

## Unreleased

### Fixed

- Hub and gates now share `GATEPOST_TLS_SERVER_NAME`, which must match the DNS name in the hub certificate. Gates use it for the hub RPC handshake and default HTTPS ticket download; the hub accepts only that name on its TLS ticket listener. Both validate the name at startup and default to `hub.venue.lan` when unset. `GATEPOST_STATUS_HOSTS` still applies only to plaintext status requests.
- `lab/monitoring-check.sh` no longer fails with "a monitored gate has not installed its ticket list" when `GATEPOST_GRAFANA_ADMIN_PASSWORD` is unset. The wait for each gate's ticket list ran `docker compose exec` through `lab/monitoring.yaml`, which requires the password, before the check generated its temporary one; it now uses the venue compose file only.
- A gate whose certificate the hub rejects now always reports the rejection: `event=hub_link ... reason=rejected_by_peer` and, for its ticket download, `curl=56 reason=connection`. With TLS 1.3 the hub could close the connection while the gate's last handshake messages were still unread, which turned the close into a reset. A gate that received the reset before reading the alert logged `reason=timeout`, and its download `curl=55`. After a failed handshake the hub now closes its sending side first and reads what the client still sends, for at most 500 ms, before closing the connection.

### Security

- The build and lab images now install Debian packages from the 2026-12-01 snapshot. The 2026-10-30 snapshot predates later bookworm security updates, including apt, PAM, zlib, zstd and the kernel headers, so the release image scan failed with 256 high and 4 critical findings that already had fixed versions.

### Known issues

- With `--hub` set to a host name, a gate's ticket-list download resolves the name through libcurl on the scan loop. If the DNS server does not answer, that download runs past the 300 ms limit until the system resolver gives up (about 20 seconds with two unresponsive name servers), scans wait meanwhile, and the wait recurs with the download repeated every 20 seconds; stopping the gate waits too. Configure `--hub` with an IP address. `hub_integration` and `hub_link_logs` time out in the same environment.
- On Docker Engine for Linux, files the containers write under `build/` and `lab/runtime/` belong to root, so host-side scripts that write there afterwards fail with `Permission denied`. Run `sudo chown -R "$USER" build lab/runtime` and retry.

## 1.0.0 - 2026-11-02

- Integrated local scanning, hub admission, offline journals and reports, and atomic ticket-list installation in one `gated` daemon.
- Verified Ed25519-signed event tickets on the gate before hub contact, with a per-gate HMAC on scans and offline reports.
- Moved TLS 1.3 mutual authentication into the C hub and gate clients; the gate certificate device ID must match its claimed ID. Hub-to-data-centre sync uses HTTPS with a client certificate.
- Reproduced the north-entrance PMTU fault and confirmed that a real gate installs the repaired list with a matching ETag and hash.
- Added a provisioned Venue entrance dashboard for scan traffic, rejections, p50/p95/p99 decision latency, gate heartbeats, seconds since ticket-list confirmation, and data-centre sync runs.
- Added separate Debian packages, hardened systemd units, release SBOM generation and pinned Trivy image scans. The build and lab images use digest-pinned third-party bases.

Synthetic tickets and lab-issued keys remain test fixtures. See [security policy](SECURITY.md), [package setup](docs/operations/packages.md), and [logging compatibility](docs/operations/logging.md).
