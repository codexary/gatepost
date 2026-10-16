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
leaves it. Gates hold only public keys. The key id identifies the public key to
use, allowing two keys to be valid while one replaces the other. Public keys must
reach gates through authenticated provisioning. Retire an old public key only after
its tickets no longer need to be accepted.

A signature authenticates the issuer and detects changes to the fields; it does not
hide them or prevent someone from copying an entire valid barcode. Admission and
duplicate-use decisions still require ticket state.

## Gate configuration and admission

Set `GATEPOST_PUBLIC_KEYS` to a keyring file and `GATEPOST_EVENT_ID` to the event
whose tickets this gate admits. The keyring contains one or two LF-separated lines
of `key-id:public-key-hex`; the final LF is optional. Each id follows the field rules
above and must be unique. Each public key is exactly 64 hexadecimal characters.
Empty files, extra or blank lines, invalid ids and malformed keys fail startup.
A missing event id or one that violates the field rules above also fails startup.
For a key transition, provision both old and new public keys with distinct ids before
issuing tickets under the new id.

For each scan, the gate checks the exact barcode format, selects the public key by
id and verifies the Ed25519 signature over the signed message. Only lowercase
signature hex is accepted; uppercase hex, unknown ids and invalid signatures are
rejected. It then compares the event parsed during verification with
`GATEPOST_EVENT_ID`, looks up the **full barcode** in the installed text ticket list,
and only then asks the hub for admission. Without a hub response it uses the local
ticket state as before. A valid signature alone does not admit an unlisted ticket.
With public keys configured, legacy `GP-` plus 12 digits barcodes are always rejected,
so switching a gate to signed mode requires installing a signed ticket list at the same time.

Mapped `.gpb` lists do not support signed barcodes: their keys remain limited to
32 bytes. With public keys configured, a `.gpb` list path makes the gate exit before
reading scans, with `event=startup state=failed reason=signed_tickets_need_text_list`
in its structured startup log. Use a text ticket list for signed tickets.

Without `GATEPOST_PUBLIC_KEYS`, admission is unchanged: the gate accepts only the
legacy `GP-` plus 12 digits format and checks the list and ticket state as before.
Barcode buffers allow 511 bytes plus NUL, including the 388-byte signed format.

## Rejection diagnostics

For a refused offline report, the gate logs `event=offline_upload`
`state=failed reason=hub_refused offset=...` once per reason and offset. The gate
only learns that the hub refused; find the cause in the hub's `event=report ...
reason=...` line at the same time, for example `mac_missing` for a journal line
written before gate MAC keys existed.

After the relay/LED decision, a rejected scan writes one INFO `event=scan` line
with `gate`, a scan field, `result=REJECT` and `reason`. The reasons are `malformed`
(format), `signature_invalid` (including an unknown key id), `event_mismatch`,
`not_in_list`, `already_used` (local decision) and `hub_rejected` (hub response).
ACCEPT adds no scan diagnostic.

The scan field follows one format-only rule, independent of admission mode:

- `ticket=<ticket-id>` for a barcode in the canonical signed format
  (`gate_ticket_parse` succeeds; the id is unauthenticated);
- `ticket=<code>` for a legacy code, `GP-` plus exactly 12 digits;
- `length=<bytes>` for anything else.

Gate diagnostics use this rule in both modes. The signed-mode decision LOG uses
`<field> result=ACCEPT|REJECT` with the same field. Neither contains a whole signed
barcode, signature hex or key material. A legacy code in signed mode is logged
as `ticket=<code>` with rejection reason `malformed`.
Unsigned mode keeps `barcode=... result=...` in the decision LOG; its rejection
reasons omit the signature and event checks.

The hub writes one `event=scan` or `event=report` line for each refused scan
or report, at WARN level (ERROR for storage failures), with `result=ERROR`
and a `reason`:

- `mac_missing`: a binary scan lacks its gate/sequence/MAC envelope, or a report
  lacks its MAC field.
- `unknown_gate`: no usable hub MAC key file exists for the claimed gate
  (missing, unreadable or malformed).
- `mac_invalid`: the supplied MAC has invalid encoding or does not match.
- `invalid_barcode`: a binary scan has an empty, over-long or NUL-containing
  barcode, with or without MAC keys configured.
- `invalid_report`: report fields are invalid.
- `report_conflict`: the report id is already stored with a different gate or barcode.
- `storage_failed`: the hub could not store the report (ERROR level).
- `mac_required`: a line-protocol `SCAN` is refused because gate MAC keys are
  configured.

The hub applies the scan-field rule above on every scan diagnostic and any report
line naming a ticket, with or without MAC keys configured. If a malformed envelope
provides no barcode boundary, the length is that of the payload. The hub holds no ticket signing keys and does not verify ticket
signatures: the parsed id is unauthenticated. These diagnostics never contain a whole signed
barcode, signature hex, MAC or key. A claimed gate is logged only if it has
1–63 characters from `[A-Za-z0-9-]`; otherwise it is `unknown`.

Wire replies and metrics are unchanged. Without MAC keys, accepted and rejected
scans retain their INFO result and timing fields. An already recorded report id
with the same gate and barcode still succeeds without a diagnostic: it is already
counted. There is no `replay` reason or per-gate sequence tracking; after a gate's
`offset_reset`, re-uploading the journal must not generate one line per report.

## Stand-in tool

`ticket_sign` is a stand-in for the data centre's issuing system, used by the tests
and the lab. Build the `ticket_sign`, `test_ticket_signature` and `test_ticket_sign`
targets, then run `ctest --test-dir build -R '^ticket_(signature|sign)$' --output-on-failure`
when using `build` as the build directory. The build image pins
`libsodium-dev=1.0.18-1+deb12u1`; only the signing and verification library, `gated`,
the hub, the signing tool and their related tests link libsodium.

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
