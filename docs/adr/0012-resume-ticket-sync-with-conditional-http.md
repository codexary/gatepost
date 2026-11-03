English | [简体中文](0012-resume-ticket-sync-with-conditional-http.zh-CN.md)

# ADR 0012: Resume ticket sync with conditional HTTP

- Status: Accepted
- Date: 2026-08-05
- Decision makers: Ingrid Larsen, Ben Carter, Mateo Rossi, Noah Williams
- Consulted: Wang Hao for the data-centre side; Yuki Tanaka for the venue uplink
- Field validation: Fatima Zahra

## Context

The data centre will publish a full season list of about 64 MB. Venue hubs download it across a shared uplink that has dropped before. In the lab, a nine-second router cut left a partial file; the first resume implementation appended one duplicate byte. Fatima also needs to establish which list each gate has installed. A successful transfer to the hub alone cannot answer her question.

In this system the quoted ETag is the SHA-256 of the file body. This is our data-centre and hub convention, not an HTTP requirement.

## Decision

The hub keeps incomplete data in `.part` and its ETag in `.etag`. A resume asks for `Range` from the next missing byte and sends `If-Range`. If the server instead returns a full `200`, the hub truncates and rewrites the partial file. It accepts `206` only if `Content-Range` begins at the saved length, then verifies the whole file against the SHA-256 in the ETag before installing it. A final `If-None-Match` request must return `304` for the same representation.

The hub serves `/tickets` over HTTP on port 8081, with ETag, conditional `304`, and one open-ended byte range. It requires exactly one allowed `Host`. Gates fetch from the hub on startup and every 20 seconds, sending `If-None-Match` when their saved ETag matches an installed list. For a `200` response, each gate checks `X-Content-SHA256` against the full downloaded body, writes a temporary file, calls `fsync`, prepares and syncs temporary ETag metadata, and uses `rename` to install. It keeps a hard link to the old list until the ETag rename succeeds, restores the old list if an ordinary install step fails, and reloads while carrying used marks for matching tickets. A failed fetch leaves the old list in use.

## Options considered

- Restart every download at byte zero: simpler, but repeats a large prefix after each uplink drop.
- Let every gate download from the data centre: avoids hub distribution, but multiplies traffic over the same shared uplink and makes each gate depend on that connection.
- Let the hub resume and verify one download, then serve gates locally: adopted.

## Consequences

The lab cut and checksum comparison establish that the corrected range starts at the saved length and the completed file matches the data-centre body. The gate tests cover a corrupt body, failed ETag write or rename, conditional responses, and retention of the old list on handled failure. These checks do not make the two renames one atomic transaction, and there is no directory `fsync` after either rename. `GATEPOST_TEST_META_WRITE_FAIL` and `GATEPOST_TEST_META_RENAME_FAIL` exist for fault injection in tests and are compiled only into the test builds (`gated-test`), not into the release binary.

Delivery has two steps. The hub now downloads and verifies the season binary list at `/tmp/gatepost-tickets.gpb`, but its `/tickets` handler serves the text list passed when the hub started. The hub's own admission decisions also use that text list. The verified season list is not yet used by the hub or passed to gates. Connecting it requires the hub to use the same mapped list as gates and preserve used marks during reload; the team will do that later. An ETag proving that a gate has installed the hub-served list must not be described as proof that it has installed the season list.

## Validation (added 2026-08-06)

Noah examined a list and an `.etag` that no longer belong together. A crash between the two renames leaves, in the code's order, a new list with the old ETag, and the conditional request then receives a full `200`. The dangerous pair is the reverse, an old list with the new ETag (for example after an old list is copied back): the conditional request receives `304` while the old list remains. Mateo added a check at the start of each fetch: compare the saved ETag with the installed file, drop mismatched metadata, log `event=ticket_etag state=dropped reason=list_mismatch`, and fetch without the condition. The HTTP distribution test creates this mismatch and checks recovery.

## Addendum (2026-08-07)

Noah found in the lab that neither gate had installed a list from the hub and neither logged the failure. A gate started with `--hub 10.77.20.10:7000` asks `http://10.77.20.10:8081/tickets` and sends `Host: 10.77.20.10:8081`. The hub's default Host list has names and loopback values, so it returned `400`. The lab now lists the address in `GATEPOST_STATUS_HOSTS`; this variable replaces the default list, so operators must include every name they still need. A gate logs `event=ticket_fetch state=failed http=… curl=…` once when fetching begins to fail and `state=recovered` once when it succeeds again. `lab/http-sync-install.sh` compares the ETag served by the hub with both gates' saved ETags and fails if either differs.
