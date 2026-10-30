English | [简体中文](monitoring.zh-CN.md)

# Venue entrance monitoring

Start the venue lab as described in [the lab guide](../../lab/README.md). Monitoring is optional. Set a Grafana administrator password, then start the two extra services from the repository root:

```sh
export GATEPOST_GRAFANA_ADMIN_PASSWORD="$(openssl rand -hex 24)"
docker compose -f lab/compose.yaml -f lab/monitoring.yaml up -d --wait prometheus grafana
```

Open Grafana at `http://127.0.0.1:28080` and sign in as `admin` with that password. Prometheus is at `http://127.0.0.1:28090`. Both ports bind only to the local machine. To stop monitoring and remove its anonymous data volumes while keeping the venue running:

```sh
docker compose -f lab/compose.yaml -f lab/monitoring.yaml rm -sfv prometheus grafana
```

The password is needed only for commands that include `lab/monitoring.yaml`. The default lab and its drills run without it. With the venue already running, `sh lab/monitoring-check.sh` starts the two services, checks every dashboard query and Grafana provisioning, then removes only those services and their anonymous volumes. If either monitoring service is already running, the check exits without removing anything; stop monitoring with the command above and run it again. The check generates a temporary random password if none was set.

The **Venue entrance** dashboard reads the hub's staff-side `/metrics` route. Prometheus scrapes `10.77.20.10:8081` every five seconds. Every panel is limited to the `gate-hub` scrape job.

| Row | Panel | On-call reading |
| --- | --- | --- |
| Traffic | Scans per second by gate and result | Compare accept, used-ticket rejection, unknown-ticket rejection and error rates by gate. |
| Errors | Ticket HTTP errors | `/tickets` replies other than 200, 206 or 304, grouped by status. `incomplete` means the hub could not hand the whole reply to the kernel; a reply the kernel accepted in full counts as 200 or 206 even if the gate never received it; see [ADR 0020](../adr/0020-keep-path-mtu-feedback-and-check-each-gate-list.md), limit 1. A rising `404` means a gate is fetching from 8081 on a TLS hub. |
| Errors | TLS handshake failures | Check the listener and reason to distinguish gate RPC from the status listener. |
| Errors | Rejections by result | Compare `reject_used` and `reject_unknown` by gate. |
| Errors | Data-centre sync runs | Compare successful and failed synchronization runs in the last minute. |
| Latency | Decision latency p50, p95 and p99 | Compare the gate decision percentiles with the 300 ms scan deadline. |
| Gate lists | Gate list status | One row per gate that has identified itself and sent a heartbeat: 2 means green `current`, 1 means red `stale`, and 0 means orange `unknown`. `stale` means the gate reports a different list from the one the hub serves; `unknown` means it reports no valid version and is not an error by itself. |
| Gate lists | Seconds since list confirmation | Read the gate's reported confirmation age together with seconds since its last heartbeat. A disconnected gate's last report may be old. |
| Saturation | Gates heard from in the last 30 s | Counts gates whose last STATS or CONFIG heartbeat was less than 30 seconds ago. `gatepost_connected_gates` counts connections open at that moment and is usually 0 because gates use short connections. |
| Saturation | Seconds since last heartbeat | Time since each gate's last STATS or CONFIG report. Rising age calls for a connection check. |
| Saturation | Worker queue depth | Gate connections waiting for a hub worker. |
| Saturation | Hub list version | The active hub ticket list's SHA-256 version. |

CONFIG does not carry a MAC, so list status is the gate's reported state. Read it alongside connection and heartbeat age before acting on a stale value.
