[简体中文](0014-report-offline-admissions-over-tcp.zh-CN.md) | English

# ADR 0014: Report offline admissions over TCP

Status: Accepted  
Date: 2026-09-01  
Decision makers: Ingrid Larsen, Ben Carter, Mateo Rossi, Noah Williams  
Consulted: Yuki Tanaka (venue networks)  
Field reconciliation: Fatima Zahra

## Context

During the evening event on 2026-08-22, a venue switch restart disconnected the gates from the hub for about three minutes. Gates continued admitting tickets according to the existing offline rule: each gate decides from its own ticket list and used marks. Afterwards the team could not list which tickets had been admitted offline or at which gate. Gates connect to the hub address configured by `--hub`. The framed TCP protocol already carries gate requests and replies.

A transport acknowledgement would not establish that a report was durably recorded. If the hub saves a report but its reply is lost, the gate must be able to retry the same admission without creating a second record. Conversely, admissions of the same ticket at different gates must remain separately visible.

## Decision

For every offline admission, the gate generates a random 128-bit scan ID, appends the ID, gate ID and barcode to its offline log, and calls `fsync` before opening the relay. After writing, it also syncs the parent directory until one sync succeeds in the process, so a log created by this call, or left by a run that stopped before syncing the directory, keeps its directory entry. On a reachable hub link, the gate sends log entries through the existing framed TCP protocol as `GATE_REPORT`; it advances its in-process upload position only after `GATE_REPORT_REPLY` with `RECORDED`.

The hub appends a new report and syncs its report file before replying `RECORDED`. It records each scan ID once: an identical retry receives the same success reply, while reuse of an ID with different content is rejected. It checks both the in-memory index and the report file before appending. Separate scan IDs for the same barcode from different gates remain separate records; the hub counts them in `/status` as `offline_duplicates`.

## Options considered

- **UDP reports.** Noah measured 100 datagrams per run, with stop-and-wait and an eight-packet window at 0%, 5% and 20% random loss in the lab. In the 20% sample, window 1 took 5580 ms with 16 retransmissions; window 8 took 3844 ms with 126 retransmissions. A UDP report path would still need per-gate state, loss and retry handling, durable identity, and confirmation that the hub had saved each report. The measurements are single random samples, not a production throughput benchmark.
- **No offline log.** This keeps the existing fallback admission rule but leaves no way to reconstruct the missing admission list after connectivity returns.

## Consequences

Gates can still admit the same ticket while isolated. The hub reveals the conflict afterwards; it cannot prevent an admission that already happened. `/status` gives an aggregate duplicate count, not a per-ticket or per-gate list. Staff use the retained hub report file for that detail. The gate retains its offline log after reports are accepted; this decision does not delete or truncate it. The hub rebuilds its report index and duplicate count from its file at startup. If an in-memory index update fails after the append, a retry avoids a duplicate file entry but the current `/status` count can lag until that rebuild. Gate and hub require writable persistent log paths. The gate holds its upload position in the running process's memory.

## Validation (added 2026-09-02)

The `udp_scan` test covers oversized datagrams and separate gate sessions. It also has the client send two packets through a window of one and injects ACK 2 after sequence 1 arrives: the old code accepts that ACK and reports both packets delivered without ever sending sequence 2; the fixed client rejects it and sends sequence 2 only after ACK 1. The offline report test stops the hub, admits the same synthetic ticket at two gates, checks both reports and the duplicate count, and checks a retry of an ID already on disk. The `offline_fsync` test checks successful `fsync` calls for the gate log and then its parent directory, once starting with no log and once with an empty log a previous run left behind; the `report_fsync` test runs the same two checks on the hub report file. The lab drill stops and restarts the hub: both gates print `ACCEPT`, `/status` reports `"offline_duplicates":1`, and the hub report file has two lines.
