English | [简体中文](0003-bound-hub-workers.zh-CN.md)

# ADR 0003: Bound hub workers and ask the hub for online admission

## Status

Accepted, 2026-03-30.

## Context

One venue hub must answer many gates. A connection may remain idle while other gates need a decision. Creating a thread for every accepted connection makes the number of threads depend on clients. Gates also keep separate local ticket stores: a local `used` bit cannot coordinate two gates while the hub is reachable.

## Decision

Keep `per-connection` mode for comparison. In `pool` mode, the accept thread places socket descriptors in a 64-slot ring queue. Eight detached pthread workers take descriptors from it and serve each connection until it closes. A mutex protects queue indices and count. `not_empty` and `not_full` condition variables wake waiting workers and the producer; every wait rechecks its condition in a `while` loop.

For a locally known, well-formed barcode, `gated --hub HOST:PORT` resolves the hub name in a separate process at startup and every second, with each attempt limited to 300 ms, retaining the last successful address; it sends `SCAN gate-id barcode` with a separate 300 ms deadline for connection, sending and response. Each hub `SCAN` calls `gate_store_use` and replies `ACCEPT` or `REJECT`; the gate treats that reply as authoritative and lights its network LED. If the request fails or the response is invalid, the gate turns the network LED off and uses its own `used` state. It rejects malformed or locally unknown barcodes without asking the hub. The hub logs each scan decision and each connection open and close as `key=value` fields. The gate logs `event=hub_link` only when the link state changes, including an offline reason. `scripts/quick-start.py` starts one hub and two gates and shows these decisions and logs.

## Alternatives considered

- One detached thread per connection has a direct control flow, but thread count has no application-level bound.
- An event loop could prevent idle sockets from occupying workers, but requires explicit per-connection state and is beyond this change.
- Local-only admission keeps each gate independent, but two gates cannot see each other's `used` state while online.
- Rejecting every scan when the hub is unavailable would preserve a single online authority but stop entry during a hub or network outage.

## Consequences

The pool fixes serving workers at eight and holds at most 64 accepted sockets in its queue. A full queue stops the accept thread until a worker removes one descriptor. The kernel's listen backlog may still contain connections. Eight idle clients can occupy every worker, so a queued request can exceed the gate's deadline and trigger local fallback.

The hub is the authority across gates only while it can answer. During an outage, two gates can each admit the same unused ticket once. The current local fallback is in memory; it does not reconcile those admissions after reconnection. The shared hub ticket store is modified by workers without a ticket-level synchronization rule. Concurrent `SCAN` requests can therefore race; that needs a separate fix. This protocol is a temporary LF-terminated line exchange on loopback, not the later venue protocol or deployment topology.
