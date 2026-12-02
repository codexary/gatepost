English | [简体中文](packages.zh-CN.md)

# Debian packages and device setup

The release build produces separate `gatepost-gated` and `gatepost-gate-hub` Debian packages for the build architecture. From the repository root:

```sh
./scripts/dev.sh build-image
./scripts/dev.sh test release
docker run --rm -v "$PWD:/src" -w /src gatepost-build:current sh -c 'cmake --install build/release --prefix /tmp/gatepost-stage && cpack --config build/release/CPackConfig.cmake -G DEB -B build/packages'
```

`cmake --install` places the binaries under `usr/bin`, service units under `usr/lib/systemd/system`, launchers under `usr/lib/gatepost`, and example configuration under `etc/gatepost` relative to the chosen prefix. CPack packages those paths as `/usr/bin`, `/usr/lib/...` and `/etc/gatepost/...`. The package scripts create the `gatepost` system user and group, the persistent state directory, and restricted credential directories. The `/etc/gatepost` configuration files are Debian conffiles. Packages do not enable or start a service automatically.

Install only the package needed on each host. Replace the values in `/etc/gatepost/gated.env` or `gate-hub.env` and the hub configuration. Install trusted CA, chain and private-key files under `/etc/gatepost/credentials/` with root-only access. The hub also loads its SMTP CA and password from this directory. The units use `LoadCredential=` to pass those TLS files into each service's private credential directory. Install per-gate HMAC keys under `/etc/gatepost/mac-keys/gate/GATE_ID.hex` on a gate and `/etc/gatepost/mac-keys/hub/GATE_ID.hex` on the hub; restrict each file to the service group. Install the public ticket-signing keys at the path set by `GATEPOST_PUBLIC_KEYS`, and install signed tickets in `/var/lib/gatepost/tickets.txt`. The key names and gate ID must match the certificate device ID.

Set `GATEPOST_TLS_SERVER_NAME` on both the hub and every gate to the same DNS name in the hub certificate's subjectAltName. The gate uses it for SNI and certificate verification on port 7000 and for its default HTTPS ticket URL on port 8444, while `GATEPOST_HUB` selects the connection address. The hub's TLS ticket listener accepts only that name, with or without `:8444` in the HTTP Host header. If unset, the name defaults to `hub.venue.lan` on both programs. An invalid DNS host name prevents either program from starting and logs `event=startup state=failed reason=invalid_tls_server_name`. `GATEPOST_STATUS_HOSTS` controls only the plaintext listener on port 8081.

The gate unit uses `/dev/ttyACM0` and `/dev/gpiochip0` by default; adjust the environment file and grant the `gatepost` user the device access needed by the hardware. Validate on the target system with `systemd-analyze verify /usr/lib/systemd/system/gated.service /usr/lib/systemd/system/gate-hub.service`, then enable the applicable service. The units set `NoNewPrivileges`, `ProtectSystem=strict`, `ProtectHome`, `PrivateTmp`, kernel and cgroup protections, and a writable state directory. See [logging compatibility](logging.md) for the journal and durable admission record boundaries. Test keys created by `lab/keys.sh` are for the local lab only.
