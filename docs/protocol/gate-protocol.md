English | [简体中文](gate-protocol.zh-CN.md)

# Gate protocol, version 2

All integers are unsigned and network byte order. Each TCP connection carries zero or more frames. The 16-byte header is followed by exactly `length` payload bytes; maximum payload is 4096 bytes. A receiver accumulates bytes until the header and payload are complete. A short read is ordinary, while a closed connection with a partial frame is truncated.

With `GATEPOST_TLS_CA`, `GATEPOST_TLS_CERT` and `GATEPOST_TLS_KEY` configured, the hub gate port carries only the framed protocol inside TLS 1.3 and requires a gate client certificate. Its URI SAN `urn:elsworne:gatepost:gate:<id>` names the gate; the first frame must be HELLO with that same id, and scan MAC envelopes and report gate fields must match it. With none of the three variables set, the port stays plaintext; a partial configuration refuses to start. Set `GATEPOST_TLS_SERVER_NAME` to the same hub certificate DNS name on the hub and gates (default `hub.venue.lan`). The gate verifies the hub against it and presents its own device certificate; the hub uses it to check the TLS ticket listener's HTTP Host header.

| Offset | Size | Field |
|---|---:|---|
| 0 | 4 | ASCII `GTP1` magic |
| 4 | 1 | version (`2` current, `1` temporary compatibility) |
| 5 | 1 | message type |
| 6 | 2 | reserved, zero |
| 8 | 4 | payload length, 0–4096 |
| 12 | 4 | request ID, echoed in response |

Types: `1 LOOKUP` → `2 LOOKUP_REPLY`, `3 SCAN` → `4 SCAN_REPLY`, `5 CONFIG` → `6 CONFIG_REPLY`, `7 HELLO` → `8 HELLO_REPLY`, `9 REPORT` → `10 REPORT_REPLY`, and `127 ERROR`. LOOKUP and SCAN payloads are barcode bytes, without NUL. Replies carry `FOUND`, `MISSING`, `ACCEPT`, or `REJECT`. CONFIG carries `list=<64 lowercase SHA-256 hex> confirmed_age=<whole seconds>` after a successful list fetch, `list=<64 lowercase SHA-256 hex>` for an installed list not yet confirmed since start, or `list=none` when no verified list is installed. The optional age is a decimal integer from 0 to 31536000. An empty CONFIG payload remains accepted for gates not yet upgraded. The reply remains `scans=N tickets=N`; an invalid payload gets that reply and a warning, with the gate's list state unknown. If a hub not yet upgraded answers a non-empty CONFIG with ERROR, the gate retries one empty CONFIG on the same connection. HELLO carries the gate ID and refreshes the hub link monitor. REPORT carries `<scan-id> <gate-id> <barcode>`; the scan ID is a durable 128-bit random value encoded as 32 lowercase hex digits. The hub fsyncs a report log before replying `RECORDED`. A repeated scan ID with identical data receives the same reply without a second record; a changed payload under that ID receives ERROR. The hub compares offline admissions by barcode across gate IDs and exposes the duplicate count in `/status`. Scan decisions and reports use TCP; UDP is used only for the venue reliability measurement. Unknown types receive ERROR with the same request ID. Malformed magic, reserved bits, or excessive length closes the connection.

Connection state: connect → read header → validate length/version → read payload → dispatch → send matching response → repeat; EOF closes. The gate applies a 300 ms overall deadline to each scan RPC. The hub caches the last eight requests and replies per connection. A retry with the same ID and identical type and payload gets its cached reply; reusing an ID with different content gets ERROR. Reconnecting starts a new cache. Durable offline reports use their own scan IDs.

In plaintext mode, the hub detects the first four bytes of each connection: `GTP1` selects frames, while other bytes select the older text-line protocol. The probe has a 100 ms deadline. A client that sends fewer than four bytes is closed and logged as `event=protocol_probe state=incomplete`; it cannot occupy a pool worker indefinitely. A framed gate sends HELLO before SCAN so the hub can attribute scans and connection metrics to the gate. The text-line protocol is removed in the next major release after operators have upgraded their gates. While it remains, the hub logs legacy use with the peer address and counts these connections in `/status` so staff can identify remaining old gates. Version 1 framed requests are accepted for the same window; version 3 and higher are rejected.

Once gate keys are configured with `GATEPOST_MAC_KEY_DIR`, the text-line protocol's `SCAN` replies `ERROR`, and gates must use the binary protocol with a MAC.
