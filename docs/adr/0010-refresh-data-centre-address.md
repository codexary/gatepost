English | [简体中文](0010-refresh-data-centre-address.zh-CN.md)

# ADR 0010: Refresh the data-centre address

- Status: Accepted
- Date: 2026-07-08
- Decision makers: Ingrid Larsen, Ben Carter, Yuki Tanaka, Noah Williams; Wang Hao consulted for the data-centre side; Fatima Zahra owns field validation

## Context

For Grace Kim's venue, the hub checks the TCP link to `api.elsworne.example:8080` before ticket-list fetching is connected. The first version resolved the name when the probe thread started, copied the first IPv4 address, and reused it indefinitely. On 2026-07-06 Wang Hao announced that the API would move on 2026-07-14. In Yuki's venue-lab rehearsal on 2026-07-07, dnsmasq answered `10.77.30.11` after the record changed, but the hub kept connecting to `10.77.30.10` after the old service stopped. This was a lab finding, not a venue incident.

`getaddrinfo` returns address candidates without their DNS TTL and can wait while a resolver is unavailable. A TCP probe establishes and closes a connection; it does not validate the HTTP API or fetch a ticket list.

## Decision

The probe refreshes when at least five seconds have passed since the last successful lookup, and on the next round after all connection attempts fail. It copies and tries every returned IPv4 stream address. A separate resolver thread calls `getaddrinfo`; the probe waits at most one second on a condition variable using `CLOCK_MONOTONIC`. A late result remains available for a later round. Each TCP connection attempt has a two-second `SO_SNDTIMEO`.

If lookup fails after an earlier success, the probe may use the last good address list while no more than 30 seconds have elapsed since that success. After the limit it clears the addresses, logs `state=failed reason=stale_expired` at ERROR, and stops using them while it keeps retrying lookup. A name that has never resolved logs `state=failed reason=never_resolved`. The probe logs each DNS state change once. Normal rounds end with a three-second sleep; in a healthy run the five-second threshold is usually reached every second round, about every six seconds.

## Alternatives considered

- Retain the startup address indefinitely: it failed Yuki's move rehearsal.
- Discard addresses immediately on lookup failure: a brief resolver outage would interrupt a still-reachable data-centre link.
- Resolve on every probe round: it would repeat work before the local five-second TTL has elapsed.
- Pin a numeric address on each hub: the service move would require changing every venue hub.

## Consequences

The bounded stale period permits short resolver outages without trusting an old address forever. The one-second deadline bounds the probe's wait, not the resolver thread's lifetime. Trying multiple candidates may make a full connection round longer than two seconds.

Two limits remain. When a lookup fails after the probe's deadline, the worker may finish before the next round; that round collects its finished result without starting another query. A query gap of about seven seconds can result from a four-second round and a three-second round, and the first finished result after resolver restart may belong to a query sent during the outage. Also, `dc_dns` logs state changes and `dc_link` logs link-state changes, so an address move while the TCP link stays connected produces no new address log. Field validation needs connection-level evidence to identify the current destination.

## Validation (added 2026-07-10)

The `dc_dns_update` unit tests cover a name that never resolved, a successful lookup followed by expiry after 30 seconds, and recovery. The probe uses `CLOCK_MONOTONIC` both for elapsed time and for the lookup condition variable. The lab-independent failure test checks that `never_resolved` is logged while the hub still answers `STATS`. The debug suite passed 18 of 18 tests.

Noah's 38-second stopped-resolver drill logged `resolved`, `stale grace_s=30`, and then ERROR `failed reason=stale_expired`. In three further trials, the resolver was stopped for 12 seconds. Cached-address TCP connections remained reachable and every SYN-ACK arrived within 0.2 ms. Probe rounds took about 4.0 or 3.0 seconds; unanswered queries were 3.0, 4.0, or 7.0 seconds apart. Recovery was logged 3.62, 4.73, and 0.66 seconds after the resolver restarted. The seven-second gaps and late-result behavior remain known operational limits.
