English | [简体中文](0006-ticket-list-arena.zh-CN.md)

# ADR 0006: Use one barcode arena and bound ticket reloads

## Status

Accepted, Thursday 2026-05-14.

## Context

At the 2026-05-09 event, gates ran the fixed-field layout of that time: each record contained a 64-byte `barcode` field for a 15-character Gatepost barcode. The parent kept the old record array while building a new one on reload. That version had no per-barcode `malloc`, so the later per-barcode leak did not cause the venue RSS climb. Mateo then switched to exact-size barcode allocations to reduce the per-record cost. His first change omitted the per-barcode free loop. LeakSanitizer and Valgrind Memcheck each found 76 bytes in 13 lost allocations in the small unit tests. Noah found the leak in review, and Mateo fixed it before the change reached a venue. Repeated 30,000, 10,000 and 20,000-ticket loads still made many short-lived allocations. RSS or allocator free space alone does not prove a leak.

The device planning split is 512 MiB total: 256 MiB for the OS, scanner, logs and other services; 128 MiB for page cache and transient work; at most 128 MiB for `gated`. A reload has both lists alive at once. A file may also change while it is being read.

## Decision

Open only a regular file, obtain its size, and reject an input that cannot fit the ticket-store budget before allocating the file buffer. Read the file once into a bounded buffer. Reject a short or extended read, read error, or change in size or modification time observed around the read. Scan this buffer for valid lines and count records. Before allocating the record array, check that the old record capacity, the old arena’s actual allocated bytes, the new file buffer and the new records fit within 128 MiB. `arena_bytes` includes CR LF bytes and the extra terminating zero byte. Treat the buffer as the new barcode arena: replace line endings with zero bytes and point each record to its barcode inside it. Preserve `used` by looking up each barcode in the old list. Skip sorting when the input is ordered; otherwise sort it. Reject duplicates, then install the complete new list. Free the old arena and record array together. On failure, retain the old list.

## Alternatives considered

- Keep per-record allocation and the fixed free loop: this removes the demonstrated leak with a small change but retains many allocations per reload.
- Modify the current list in place: this could lower the two-list peak but makes it harder to retain a complete usable list and its `used` flags after a read or allocation failure.
- Wait for allocation failure: this provides no predictable rejection before competing with other device work for memory.

## Consequences

In one synthetic arm64 LinuxKit 7.0.14-linuxkit run, the arena version reloaded 30,000, 10,000, 20,000 and 30,000 tickets in order; RSS samples were 2216, 1592, 1892 and 2832 kB. These samples are not a bound on peak use. The loader rejects a 128 MiB sparse input with `EFBIG` before allocating its buffer, and rejects an observed file change with `EAGAIN`. The budget applies to the counted ticket-store allocations, not every byte of `gated`; deployment still needs a process or cgroup limit and device measurements. Size and modification-time comparison cannot detect a content change that preserves both metadata values. The existing tests pin early rejection of a 128 MiB sparse file, accounting of the old CR LF arena under a 4 KiB test budget, and preservation of admission state on reload; they do not deliberately race a writer against the loader.
