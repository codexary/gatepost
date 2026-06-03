English | [简体中文](0007-map-stadium-ticket-list.zh-CN.md)

# ADR 0007: Map the stadium ticket list with memory headroom

- Status: Accepted
- Date: 2026-05-28
- Decision makers: Ingrid Larsen, Mateo Rossi, Noah Williams; Fatima Zahra owns field-device validation

## Context

Grace's Saturday 2026-06-06 stadium event needs 500,000 tickets. The v1 `.gpb` file has a 32-byte header and sorted, fixed 128-byte records. Calculated from the generator, its size is `32 + 500000 × 128 = 64,000,032` bytes. `gated` maps the file read-only and keeps admissions in a separate bitset, calculated as `(500000 + 7) / 8 = 62,500` bytes.

On Linux `7.0.14-linuxkit`, aarch64, three runs of `sh scripts/ticket-paging.sh` gave 2.603–3.336 ms and zero faults for every one of the 15 subsequent unrestricted full scans. With `--memory=32m`, all 15 subsequent full scans faulted and took 15.395–38.562 ms. The cold sparse phases had 1,954 major faults in all three runs; their time varied from 113.591 to 184.485 ms without a limit and 117.334 to 178.280 ms at 32 MiB. These observations depend on the kernel, machine, and file I/O.

## Decision

Keep fixed, barcode-sorted records. Read the file through a read-only `mmap`; track admission in a separate bitset. Use `MADV_RANDOM` and `MADV_SEQUENTIAL` in the measurement program to describe its access pattern. Plan a 128 MiB container limit for the gate with this list, subject to Fatima and Noah validating page faults, scan latency, and memory use on the field device and event workload. Do not use 32 MiB for full-list scanning at this scale.

Before mapping, bound each mapping length separately to 128 MiB and charge a 64 MiB reserve plus the old and new admission bitsets to a 128 MiB held-memory budget. File-backed read-only pages can be reclaimed and read again; the admission bitsets must remain held. From the code, a same-size stadium reload charges `67,108,864 + 62,500 + 62,500 = 67,233,864` bytes of the `134,217,728`-byte held-memory budget. Each `64,000,032`-byte mapping is below its separate `134,217,728`-byte bound, so the budget accepts this reload.

## Alternatives considered

- Load the text list into the heap: this reuses the text list's barcode arena but still needs parsing, allocations, and a sorted lookup structure.
- Limit the container to 32 MiB: every subsequent full scan in the three measured runs faults.
- Rely on `madvise` alone: access hints do not enlarge the memory available to the full scan.

## Consequences

Record `i` begins at `32 + i × 128`; binary search reads its mapped barcode. The loader checks the budget before `mmap`, then verifies each barcode has a NUL within 32 bytes and the barcodes are strictly increasing. Reload carries admitted bits by barcode, installs the new map, then retires the old map; a reload test must show that an admitted ticket is still rejected after SIGHUP.

## Validation (added 2026-06-03)

`tests/test_mapped_reload.py` checks that an admitted ticket is rejected after SIGHUP. It first failed on the mapped reload, which installed an empty admission bitset; the defect was found in development and fixed before the event, with no incident.

In three 128 MiB same-size reload runs, all reported `reload=complete admitted=preserved oom_kill=0 exit=0`. `memory.current.before` ranged from 75,943,936 to 83,628,032 bytes and `memory.current.after` from 68,755,456 to 78,426,112 bytes. Minor faults ranged from 1111–1112 before to 4918–10190 after; major faults from 1–8 before to 8–17 after. `memory.current.before` already includes the page cache left by generating the first ticket file. `memory.peak` equalled `memory.max` at 134,217,728 bytes in all three runs; the peak covers the container's whole life, including generating two ticket files of about 61 MiB each in the same container, so it shows only that this cgroup reached its limit at some point and the kernel reclaimed reclaimable pages. It does not show that the reload itself used that much memory, nor that field hardware has spare capacity.
