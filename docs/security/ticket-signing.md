English | [简体中文](ticket-signing.zh-CN.md)

# Signed ticket barcodes

The data centre signs these exact ASCII message bytes with an Ed25519 detached signature:

```text
GP1|<key-id>|<event-id>|<ticket-id>|<seat>
```

Each of the four fields is 1–63 characters from `[A-Za-z0-9-]`. Case is significant.
Empty fields, spaces, non-ASCII bytes and separators inside fields are invalid. There
are no optional fields, escaping or whitespace: each set of fields has exactly one
byte representation, so the signature binds to an unambiguous message.

The barcode is the message followed by `|` and the signature encoded as 128 lowercase
hexadecimal characters. The signature covers only the message, without the final
separator, signature text, newline or NUL terminator. Its exact maximum length is
**388 ASCII characters (388 bytes)**: `3 + (4 × 63) + 5 + 128`, accounting for `GP1`,
the four fields, five `|` separators and the signature. A C string therefore needs
389 bytes including its NUL terminator.

## Keys and issuing

The data centre holds the secret key and issues real barcodes; its secret key never
leaves it. Gates will hold only public keys. The key id identifies the public key to
use, allowing two keys to be valid while one replaces the other. Public keys must
reach gates through authenticated provisioning. Retire an old public key only after
its tickets no longer need to be accepted.

A signature authenticates the issuer and detects changes to the fields; it does not
hide them or prevent someone from copying an entire valid barcode. Admission and
duplicate-use decisions still require ticket state.

**Gates do not read signed barcodes yet.** They still accept only `GP-` followed by
12 digits. Barcode buffers now allow 511 bytes plus NUL, leaving room for the
388-byte signed format. This capacity change does not change gate admission or
the ticket list used by gates today.

## Stand-in tool

`ticket_sign` is a stand-in for the data centre's issuing system, used by the tests
and the lab. Build the `ticket_sign`, `test_ticket_signature` and `test_ticket_sign`
targets, then run `ctest --test-dir build -R '^ticket_(signature|sign)$' --output-on-failure`
when using `build` as the build directory. The build image pins
`libsodium-dev=1.0.18-1+deb12u1`; only the signing library, tool and their tests link
libsodium.

```sh
ticket_sign keygen PUBLIC SECRET
ticket_sign sign SECRET KEY_ID CSV
```

`keygen` creates a new random Ed25519 key pair. Both files are created exclusively:
existing files are not overwritten. The secret file has mode `0600`. Key files hold
hexadecimal bytes followed by one LF: 64 hex characters for the public key and 128
for the secret key. Keep generated keys in temporary storage, outside version control.

`sign` reads rows of `event,ticket,seat`, with no header, quotes, escaping or spaces.
Rows are LF-separated; the final row may omit its LF. It writes one barcode and LF
per row to standard output. Invalid fields or input/output errors produce a nonzero
exit status. Output may contain earlier rows when a later row fails; discard output
from a failed invocation. Tests generate their own keys in temporary directories and
verify the resulting signatures with libsodium.
