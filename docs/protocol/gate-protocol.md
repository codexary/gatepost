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

Types: `1 LOOKUP` → `2 LOOKUP_REPLY`, `3 SCAN` → `4 SCAN_REPLY`, `5 CONFIG` → `6 CONFIG_REPLY`, and `127 ERROR`. LOOKUP and SCAN payloads are barcode bytes, without NUL. Replies carry `FOUND`, `MISSING`, `ACCEPT`, or `REJECT`. CONFIG has no request payload and replies with `scans=N tickets=N`. Unknown types receive ERROR with the same request ID. Malformed magic, reserved bits, or excessive length closes the connection.

Connection state: connect → read header → validate length/version → read payload → dispatch → send matching response → repeat; EOF closes. The client waits one second and retries at most twice, preserving the request ID. The hub caches the last reply per connection, so a retried SCAN does not consume a ticket twice. A reconnect starts a new cache; persistent deduplication across reconnects needs a durable scan ID in a later protocol revision.

For one release, the hub accepts version 1 frames and echoes version 1 in replies. Version 3 and higher are rejected. Version 1 here means the previous *framed* gate protocol; the original text-line lab protocol is retired at this milestone. This compatibility window ends with the next release.

Commit `2716ad9` assumed one `recv` equals one frame. Test commit `216ba4a` fed a frame one byte at a time and failed (`Expected 0 Was -1`). The framing buffer fix makes that and truncated, oversized, wrong-version, and adjacent-frame tests pass.
