English | [简体中文](0013-frame-gate-rpc.zh-CN.md)

# ADR 0013: Frame gate RPC

- Status: Accepted
- Date: 2026-08-19
- Decision makers: Ingrid Larsen, Ben Carter, Mateo Rossi, Noah Williams
- Consulted: Grace Kim for the staged venue upgrade; Yuki Tanaka for the venue network
- Field validation: Fatima Zahra

## Context

A venue cannot upgrade every gate at once. Its new hub must continue to serve gates that send the existing newline-terminated `LOOKUP`, `SCAN`, and `STATS` commands. Those lines have no version or request ID. TCP delivers a byte stream: a `recv` may return part of a request or more than one request. The first frame decoder rejected a frame delivered in pieces, and a later compatibility probe held a pool worker while a client supplied fewer than four bytes.

## Options

- Extend text lines with version and request fields. This preserves readability but needs new rules to delimit and escape arbitrary payload bytes.
- Use a length-prefixed frame. The header makes message boundaries, version, and request correlation explicit. This is the chosen option.
- Change transport. That would alter deployment and network behavior beyond this decision's scope.

## Decision

Each frame starts with a 16-byte header: four ASCII bytes `GTP1`; one byte of version; one byte of type; two reserved zero bytes; a four-byte unsigned payload length; and a four-byte unsigned request ID. Multibyte values use network byte order. Payloads are at most 4096 bytes. The reader buffers until the header and the declared payload are complete, rejects invalid magic, reserved bytes, lengths, and unsupported versions, and treats EOF during a frame as truncation. The current version is 2; the hub temporarily accepts version 1 and rejects other versions.

The new gate sends `HELLO` with its gate ID and then `SCAN`; replies carry the request ID. `LOOKUP`, `SCAN`, `CONFIG`, and `HELLO` have corresponding reply types; unknown types receive `ERROR`. A `CONFIG` request has no payload. The gate's scan exchange has one 300 ms overall deadline and makes one attempt. The general `gate_rpc` helper can retry after a receive timeout using the same ID, but the scan path does not call it.

On each new connection, the hub peeks at the first four bytes. `GTP1` selects framed RPC; any other complete four-byte prefix selects the old text-line parser. The peek has a 100 ms deadline. A client that does not supply four bytes by then is closed and logged as `event=protocol_probe state=incomplete`.

For each framed connection, the hub retains the last eight request/reply pairs in a circular cache. It searches by request ID, replays the stored reply only when type and payload also match, and returns `ERROR` if the same ID carries different content. Closing the connection clears the cache. This does not guarantee once-only execution after reconnect or eviction.

## Consequences

Old text-line gates and framed gates can use one hub during the staged upgrade. The hub counts old-protocol connections in `/status`; this is a connection count, not a device count. The protocol document says to remove text-line support in the next major release after operators upgrade old gates, but sets no calendar date. Version 1 frames share that temporary compatibility period. The 100 ms probe bound also closes a slow client that has not sent four bytes in time.

## Validation (added 2026-08-21)

The split-frame unit test first failed on a partial frame and passed after buffering. The probe test first timed out behind eight incomplete connections and passed after the 100 ms bound. The compatibility test exercises an old line gate and a framed gate against one hub, including cached reply replay and changed-content rejection. The venue lab capture shows framed `HELLO` and `SCAN` with their replies; its separate text-line `STATS` check and two-byte probe check exercise both compatibility branches.
