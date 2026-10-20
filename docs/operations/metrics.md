# Hub metrics

The hub exposes Prometheus text format 0.0.4 at `GET /metrics` on its staff-side status listener, port 8081. When device TLS is configured, port 8444 serves the same routes on the same bind address to clients with venue CA-signed gate certificates. In the venue lab, `GATEPOST_STATUS_BIND=10.77.20.10` binds this listener to the staff network, while gate RPC uses port 7000. The metrics route accepts loopback and sources matching `GATEPOST_STAFF_PREFIX=10.77.20.`. Without device TLS, gates may fetch `/tickets` on port 8081. With device TLS, port 8081 answers `GET /tickets` with 404, and gates fetch the list on port 8444 using their certificates; their subnet cannot read `/metrics`. On a hub with device TLS, a rising `gatepost_http_requests_total{route="tickets",status="404"}` means some client still fetches the list from 8081, usually a gate without device TLS or one whose `GATEPOST_TICKETS_URL` is an `http://` address. Keep the status listener on a staff-only interface and set the prefix to that network in a deployment. The hub uses a bounded in-process C collector; it adds no dependency. At most 64 distinct gate labels are retained, and invalid label characters become `_`.

| Name | Type | Labels | Meaning |
| --- | --- | --- | --- |
| `gatepost_scans_total` | Counter | `gate`, `result` (`accept`, `reject_used`, `reject_unknown`, `error`) | Hub decisions by gate and result, including invalid scan requests as errors. |
| `gatepost_decision_seconds` | Histogram | `gate`, `le` on buckets | Time from receiving a SCAN line to the decision. Cumulative buckets at 1, 5, 10, 25, 50, 100 and 300 ms, plus `+Inf`; `_sum` and `_count` accompany them. The 300 ms bucket matches the gate's scan deadline. |
| `gatepost_connected_gates` | Gauge | `gate` | 1 while that gate has an identified open RPC connection, otherwise 0. Connections not yet identified appear as `unknown`. |
| `gatepost_connected_gates_count` | Gauge | None | Number of gates with an open identified RPC connection. |
| `gatepost_last_stats_age_seconds` | Gauge | `gate` | Seconds since the last text `STATS` or framed CONFIG from that gate; absent until first report. |
| `gatepost_ticket_list_info` | Gauge | `version` | Always 1 for the active hub list. Version is its SHA-256 in hex. |
| `gatepost_ticket_list_age_seconds` | Gauge | None | Seconds since the active list file's modification time. |
| `gatepost_dc_sync_attempts_total` | Counter | `outcome` (`success`, `error`) | Completed background data-centre synchronization runs. |
| `gatepost_worker_queue_depth` | Gauge | None | Gate RPC connections waiting for one of the pool workers. |
| `gatepost_http_requests_total` | Counter | `route` (`tickets`, `health`, `other`), `status` | HTTP requests on the status listener, by route and response code. The `/metrics` route is excluded. `/status` uses `health`, so dashboards can exclude it from ticket traffic. |

The gate's list response carries both an ETag and `X-Content-SHA256`; the gate checks the downloaded bytes before installing. Each list and ETag metadata replacement is prepared in temporary files, with rollback on a metadata rename failure. After a restart, the gate hashes the installed list and compares it with the SHA-256 encoded in the saved ETag. A mismatch drops the ETag and logs `event=ticket_etag state=dropped reason=list_mismatch`; the next request downloads the full list. This also recovers from a power loss between the two renames.
