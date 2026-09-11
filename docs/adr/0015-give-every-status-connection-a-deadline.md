[简体中文](0015-give-every-status-connection-a-deadline.zh-CN.md) | English

# ADR 0015: Give every status connection a deadline

- Status: Accepted
- Date: 2026-09-10
- Decision makers: Ingrid Larsen, Ben Carter, Noah Williams
- Consulted: Yuki Tanaka, venue networks
- Venue owner: Fatima Zahra

## Context

On 2026-09-05, gate5 lost power while downloading a larger ticket list from the hub's HTTP listener. Other gates logged `event=ticket_fetch state=failed` and could not refresh their lists. Fatima's request to `/status` received no reply. Gates continued admitting from their existing lists. Service recovered by itself about sixteen minutes later.

The status listener accepts and serves one connection at a time. Its request `recv` and response `send` had no application deadline. TCP retransmissions to a vanished peer can continue for many minutes; a connected peer that stops reading can keep the connection in zero-window probing indefinitely; default keepalive does not probe an idle connection for two hours. These mechanisms cannot give the status listener a useful bound.

## Decision

Give each accepted status connection ten seconds in total. Before every `recv` and `send`, set both `SO_RCVTIMEO` and `SO_SNDTIMEO` to the smaller of two seconds and the connection's remaining time. On timeout, log `event=status_client state=timeout peer=… held_ms=…` and close the connection. The listener remains serial.

## Options considered

- A thread per connection would prevent one slow client from holding all others, but adds unbounded thread creation unless admission is controlled. The venue's known clients do not yet require that concurrency.
- A fixed thread pool would bound threads and isolate a stalled connection from other workers, but also needs a bounded queue, overload policy and lifecycle management. We first bound each connection's time in the current listener.
- TCP keepalive detects some idle dead peers, but not a slow reader or a busy download, and its defaults are far beyond the venue's acceptable wait.
- Lowering `tcp_retries2` changes host-wide retransmission behaviour, does not solve a responsive zero-window peer, and makes unrelated connections more fragile.

## Consequences

The listener is still serial. A client that reconnects repeatedly can occupy it for up to ten seconds per connection while other clients wait in the accept queue. The HTTP Host check does not protect against this: it runs only after the request has been read. We accept this on the venue LAN, where status clients are our own gates and operations laptops. If clients outside that network can reach the listener, or the number of clients exceeds what the queue can wait for, we must make serving concurrent and bound both workers and the queue.

A healthy download that completes within the total deadline receives its full body. A slower legitimate download can be closed at ten seconds; the client must retry, and can use `Range` to resume from the bytes it already has. Socket timeouts alone would reset on each successful short write, so they cannot enforce this total bound.

The deadline is checked before socket reads and writes. Local file work, including ETag calculation, has no separate deadline; a disk stall can therefore hold the serial listener beyond ten seconds.

## Validation (added 2026-09-11)

The `status_deadline` test covers a silent client, a client that requests the list and stops reading, a client that reads every 1.5 seconds, and a normal client that receives the whole list. The venue lab drill cuts a ticket download and checks `/status`, another gate's fetch and the hub timeout event.
