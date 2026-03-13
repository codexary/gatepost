English | [简体中文](0001-buffer-scan-log.zh-CN.md)

# ADR 0001: Buffer diagnostic scan logs on a long-lived stream

## Status

Accepted on 2026-03-12.

## Context

After the Gate 3 crash was fixed, field staff reported a wait between scanning and the response. The [commit that added the scan log](https://github.com/codexary/gatepost/tree/e396de127b0ba8d3096a1a284db2cbc40715cdf1) reopened the log for each scan, wrote the prefix, barcode, separator, decision and newline with five `write` calls, closed it, then answered. The scanner itself calls `poll` and `read` per byte (the wait appears as `ppoll` in the recorded aarch64 trace); the ticket decision runs in userspace memory.

The recorded comparison used Docker Desktop LinuxKit `7.0.14-linuxkit` on aarch64, a debug build, and 1,000 distinct synthetic tickets sent sequentially with a response awaited after each. The earlier logger measured p50 148.3 µs and p99 840.8 µs. Round-trip latency also includes pipes, scheduling, input and ticket lookup; it cannot all be charged to logging.

## Decision

Open the diagnostic log once before scanning with `fopen(path, "a")`. Format each record with `fprintf` to a long-lived `FILE *` and allow userspace buffering. Continue to `fflush(stdout)` for each answer. Check `fclose` on normal EOF and error exit so flush failures produce an error status. The buffered logger and error-path cleanup are present in [the code at the end of this change](https://github.com/codexary/gatepost/tree/0aceec01059969810907a7710e2bbed80dc72823).

## Alternatives considered

- Reopen the file and write each field per scan: immediate handoff to the kernel, but an open, five writes and a close on each response path, with partial writes to handle.
- Hold a descriptor and combine fields into one per-scan `write`: fewer calls, but still a logging syscall before each response and explicit partial-write handling.
- Flush the `FILE *` after each scan: narrower userspace loss window on a crash, but a logging syscall remains on each response path.

## Consequences

In the same recorded environment, the buffered stream measured p50 9.8 µs and p99 117.1 µs. The single-scan trace shows `write(1, "ACCEPT\n", 7)` answering first; a 38-byte log `write` and `close` follow input EOF. These observations are not latency bounds for every device.

A crash can lose records still in the userspace buffer. Successful `write` also does not establish durable storage. This log is diagnostic, not a durable admission ledger; offline reporting needs a separate design. `tests/test_logging.py` covers the normal record, a close-time flush failure on `/dev/full`, and cleanup after stdout failure. `tests/test_device.py` checks the answer and simulator output behavior.
