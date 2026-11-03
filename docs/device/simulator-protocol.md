English | [简体中文](simulator-protocol.zh-CN.md)

# Gate device simulator protocol

This is the wire contract between `gated` and a simulator. The simulator is a TCP server; `gated` opens **two independent connections per gate**, one for scanner input and one for outputs. Each connection carries ASCII lines terminated by LF (`\n`). Scanner input lines may be at most 517 bytes **including LF** (`SCAN ` plus a 511-byte barcode and LF); all other lines remain limited to 256 bytes including LF. Senders must not emit a longer line. Receivers log and ignore unknown, malformed, or overlong lines; they discard an overlong line through its LF before accepting another. CRLF is not part of this protocol. There is no binary framing or acknowledgement. A command is complete only after LF. No command may contain an embedded LF, CR, NUL, or non-ASCII byte.

The team's browser simulator, [`gatepost-sim`](https://github.com/codexary/gatepost-sim), implements the simulator side of this protocol.

`gated` is the client for both connections. It retries a lost or refused connection once per second. The simulator accepts either connection in any order and associates it using the gate id in `HELLO`. A missing simulator is treated as unplugged hardware: `gated` logs the loss, keeps its ticket state, and continues trying. Scanner scans cannot arrive while its connection is down. Output commands issued while the outputs connection is down may be lost; the simulator must not infer a past relay action after reconnect. On each new outputs connection, `gated` sends its current network LED state after `HELLO`.

## Handshake and identifiers

Immediately after connecting to the scanner port, `gated` sends:

```text
HELLO <gate-id> scanner 1\n
```

On the outputs port it sends:

```text
HELLO <gate-id> outputs 1\n
```

The literal protocol version is `1`. `<gate-id>` is a nonempty ASCII token without whitespace, at most 63 bytes. The simulator should reject a connection without the matching `HELLO` before acting on any command. A gate id is stable across the two ports and reconnects. Port numbers and host names are selected at startup (`--scanner sim:HOST:PORT`, `--outputs sim:HOST:PORT`); they are not negotiated on the wire. Each port may serve many gates.

## Scanner connection

After `HELLO`, the simulator sends one line per barcode:

```text
SCAN <barcode>\n
```

`<barcode>` is a nonempty ASCII token of at most `GATE_BARCODE_MAX` (511) bytes, with no whitespace. It is sent exactly once per physical scan. An invalid or overlong barcode is rejected by the gate as one scan; it must never be split into multiple scans. The simulator sends no other scanner commands. `gated` logs and ignores unknown command lines.

## Outputs connection

After `HELLO`, `gated` may send:

```text
LIGHT GREEN\n
LIGHT RED\n
LIGHT OFF\n
RELAY OPEN <milliseconds>\n
LED NET ON\n
LED NET OFF\n
```

`<milliseconds>` is an unsigned decimal hold time in milliseconds. The default is 2000 and the gate may configure another positive value. `RELAY OPEN` unlocks the turnstile for that duration; the simulator owns the expiry and locks it again. `LIGHT GREEN` and `LIGHT RED` replace the current light state; `LIGHT OFF` clears both. `LED NET ON` means the gate currently considers the venue hub reachable; `OFF` means it does not. Before hub support is added, it remains off. The LED does not represent simulator connectivity.

On ACCEPT, `gated` sends `LIGHT GREEN`, then `RELAY OPEN <hold>`, then `LIGHT OFF` after the hold. On REJECT, it sends `LIGHT RED`, then `LIGHT OFF` after one second. The simulator should apply commands in arrival order. A later decision can replace an earlier light state. The relay has no `CLOSE` command: it closes when its own hold timer expires. The simulator may send `PASSED\n` when a person rotates the turnstile. `gated` logs it; it is not a new ticket decision. Unknown lines in either direction are logged and ignored.

The `stdout` output backend remains the command-line test interface and writes exactly one `ACCEPT` or `REJECT` line per scan. Those words are not simulator wire commands.

## Example

```text
scanner: gated -> simulator  HELLO gate-3 scanner 1\n
scanner: simulator -> gated  SCAN GP-000000000000\n
outputs: gated -> simulator  HELLO gate-3 outputs 1\n
outputs: gated -> simulator  LED NET OFF\n
outputs: gated -> simulator  LIGHT GREEN\n
outputs: gated -> simulator  RELAY OPEN 2000\n
outputs: simulator -> gated  PASSED\n
outputs: gated -> simulator  LIGHT OFF\n
```

Each arrow is a separate TCP connection direction. TCP may split or combine writes; parse by LF, not by `recv` calls. A simulator test should verify that two gates with the same id cannot accidentally share a scanner stream and that reconnects do not replay scans.
