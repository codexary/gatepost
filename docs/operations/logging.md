English | [简体中文](logging.zh-CN.md)

# Logging compatibility at 1.0.0

The daemons keep their existing text records in this release. `gated` writes `ACCEPT` and `REJECT` to standard output as the local device decision interface; the venue scripts and hardware adapter depend on those exact lines. The hub's status, sync and alert messages include `key=value` fields, but older diagnostic and capture scripts also parse specific text. Changing every record to a new timestamped format in this release would change those interfaces without a complete migration of the parsers and recorded incidents.

Run both services under systemd to obtain journal timestamps, service identity and priority. Filter by `_SYSTEMD_UNIT=gated.service` or `_SYSTEMD_UNIT=gate-hub.service`. Do not treat stdout decisions as an audit log: use the gate's durable admission journal and the hub's report store for admission accounting. The ticket-fetch record includes `status`, HTTP code and curl result, and on installation the ETag. A later logging migration must add a timestamp and level to every event, keep stdout device decisions stable, and update all log-parsing tests and lab scripts together.
