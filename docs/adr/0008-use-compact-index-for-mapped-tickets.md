English | [简体中文](0008-use-compact-index-for-mapped-tickets.zh-CN.md)

# ADR 0008: Use a compact hash index for mapped tickets

- Status: Rejected
- Date: 2026-06-15
- Decision makers: Ingrid Larsen, Mateo Rossi, Noah Williams; Fatima Zahra owns field-device validation

## Context

After the 2026-06-06 stadium event, Mateo asked whether binary search over the resident, sorted, 128-byte records delayed admission. A release micro-benchmark compared it with open addressing: 8-byte hash/record-number slots and a separate array of 32-byte keys. Both modes built the index before timing, used the same fixed-seed queries with roughly half hits and half misses, and gave matching checksums. On LinuxKit `7.0.14-linuxkit`, aarch64, three runs measured 167.3–203.4 ns for the binary-search p50 and 82.1–105.0 ns for the index p50, a paired reduction of 48.4%–51.9%. These are medians of 30 per-repetition averages, with query generation and formatting inside the timed loop. Cachegrind's default simulated cache settings yielded whole-process D1 misses of 1,674,392 versus 1,562,123; both totals include index construction. `perf stat` could not enable the `dTLB-load-misses` event, so hardware TLB misses were not measured. Mateo put the index on the main branch on 2026-06-10, without releasing it to venues.

Noah found that the existing full-scan measurement sent tickets in sorted order, favouring nearby record access. He added a fixed permutation, ticket `(i × 7919) mod 500000`, and compared 20,000 complete scans per run against the gate from before the index. This order is repeatable, not an arrival model. The measurements shared a machine with other services and its load varied. Each gate ran three times without a memory limit, at 96 MiB, and at 64 MiB, both without and with a same-list reload after 2,000 scans.

## Decision

Keep binary search over the read-only mapped records for `gated`. Retain `lookup_bench` and `scripts/scan-order.sh` so a later decision can compare isolated lookup cost with complete scan cost. Retract the index from the gate and its memory-budget accounting; keep the separate used-ticket bitset and the existing reload state transfer.

## Alternatives considered

- Keep the compact index: it improves the isolated lookup and eight of nine paired no-reload p99 results, but allocates and builds an index at load and reload.
- Copy full 128-byte records into a hash table: this stores fields the lookup does not need and costs still more memory.

## Consequences

In no-reload runs, p50 was 28.6–31.7 µs with the index and 29.1–32.5 µs with binary search across the three limits: no clear median gain. The index's p99 was lower in eight of nine paired runs by 7.8–76.1 µs; one 96 MiB pair went the other way. The first scan took 83.3–198.1 ms with the index versus 49.0–67.8 ms with binary search. The first scan includes gate loading; because the gate and library code differ only by the index, its build and allocations are the supported explanation, while run-to-run scheduling and file-cache variation are another possible contributor.

The scan immediately following SIGHUP waits for reload in the scan loop. Its measured ranges were 62.7–102.4 versus 47.9–50.4 ms without a limit, 97.3–130.0 versus 47.9–49.1 ms at 96 MiB, and 173.0–210.4 versus 48.6–89.1 ms at 64 MiB (index versus binary search). These durations include opening, validation, and used-state transfer; the index version also builds the new index. From the code, 500,000 tickets need 1,048,576 eight-byte slots plus 500,000 32-byte keys: 24,388,608 bytes of index per list. A same-size reload holds two indexes, and the indexed budget charge is 116,011,080 bytes including the 64 MiB reserve and two 62,500-byte used bitsets. Without the index the charge is 67,233,864 bytes. The budget charge is not a measured cgroup peak.

Re-evaluate if lookup becomes a larger fraction of the complete path, such as on slower gate hardware or with a shorter decision path; if venues need tail latency within tens of microseconds; or if lists grow markedly. Use a field-device workload and measure first scans, reload scans, memory, and the full distribution together.

## Validation (added 2026-06-16)

After the retract, `gated/`, `libgate/`, and `tests/` are identical to the code from before the index; a repeat comparison of the two gates fell within run-to-run spread. No venue incident occurred.
