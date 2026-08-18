English | [简体中文](gate-protocol.zh-CN.md)

# Gate protocol, version 2

All integers are unsigned and network byte order. Each TCP connection carries zero or more frames. The 16-byte header is followed by exactly `length` payload bytes; maximum payload is 4096 bytes. A receiver accumulates bytes until the header and payload are complete. A short read is ordinary, while a closed connection with a partial frame is truncated.

| Offset | Size | Field |
|---|---:|---|
| 0 | 4 | ASCII `GTP1` magic |
| 4 | 1 | version (`2` current, `1` temporary compatibility) |
| 5 | 1 | message type |
| 6 | 2 | reserved, zero |
| 8 | 4 | payload length, 0–4096 |
| 12 | 4 | request ID, echoed in response |

Types: `1 LOOKUP` → `2 LOOKUP_REPLY`, `3 SCAN` → `4 SCAN_REPLY`, `5 CONFIG` → `6 CONFIG_REPLY`, `7 HELLO` → `8 HELLO_REPLY`, and `127 ERROR`. LOOKUP and SCAN payloads are barcode bytes, without NUL. Replies carry `FOUND`, `MISSING`, `ACCEPT`, or `REJECT`. CONFIG has no request payload and replies with `scans=N tickets=N`. HELLO carries the gate ID and refreshes the hub link monitor. Unknown types receive ERROR with the same request ID. Malformed magic, reserved bits, or excessive length closes the connection.

Connection state: connect → read header → validate length/version → read payload → dispatch → send matching response → repeat; EOF closes. The gate applies a 300 ms overall deadline to each scan RPC. The hub caches the last eight requests and replies per connection. A retry with the same ID and identical type and payload gets its cached reply; reusing an ID with different content gets ERROR. Reconnecting starts a new cache. Durable offline reports use their own scan IDs.

For the current release, the hub detects the first four bytes of each connection: `GTP1` selects frames, while other bytes select the older text-line protocol. The probe has a 100 ms deadline. A client that sends fewer than four bytes is closed and logged as `event=protocol_probe state=incomplete`; it cannot occupy a pool worker indefinitely. A framed gate sends HELLO before SCAN so the hub can attribute scans and connection metrics to the gate. The text-line protocol is removed in the next major release after operators have upgraded their gates. While it remains, the hub logs legacy use with the peer address and counts these connections in `/status` so staff can identify remaining old gates. Version 1 framed requests are accepted for the same window; version 3 and higher are rejected.
