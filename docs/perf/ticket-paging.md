English | [简体中文](ticket-paging.zh-CN.md)

# Stadium ticket paging

`tools/gen_binary_tickets.py` writes **synthetic** sorted records. The v1 file is little-endian: a 32-byte header (`GPST0001` at bytes 0–7, unsigned 64-bit record count at 8–15, unsigned 32-bit record size 128 at 16–19, twelve zero bytes at 20–31), followed by 128-byte records. Each record has a NUL-terminated ASCII barcode in bytes 0–31, a 32-bit flags field in bytes 32–35, and 92 reserved bytes. The records themselves are the sorted index. `gated` opens `.gpb` files read-only with `mmap`; a separate bitset tracks admissions, so the mapped data stays immutable. A reload maps and validates the new file, carries admission bits by barcode, then retires the old map. Invalid or unsorted records are refused.

`scripts/ticket-paging.sh` generates 500,000 records, **64,000,032 bytes**, then runs `page_faults` in the build image with and without `--memory=32m`. The run used arm64 LinuxKit kernel **7.0.14-linuxkit**. `getrusage` reports fault deltas for each phase. `posix_fadvise(POSIX_FADV_DONTNEED)` asks the kernel to discard cached file pages before the run; it is advisory and is not a privileged global cache drop. A file already read by another process may remain cached. `MADV_RANDOM` is used for sparse reads and `MADV_SEQUENTIAL` for the full scan.

| Phase | No limit: ms / minor / major | 32 MiB: ms / minor / major |
| --- | ---: | ---: |
| Cold sparse (every 256th record) | 39.096 / 2 / 1954 | 41.310 / 2 / 1954 |
| Steady sparse | 0.019 / 0 / 0 | 0.022 / 0 / 0 |
| First full scan | 22.153 / 995 / 487 | 27.839 / 1004 / 488 |
| Next full scan | 3.168 / 0 / 0 | 18.293 / 555 / 1 |
| Fifth steady full scan | 2.768 / 0 / 0 | 13.382 / 555 / 1 |

The memory-limited full scans repeatedly fault and take roughly 4–6 times as long as the unrestricted warm scans. Faults and latency vary with host cache state; the script records the kernel and cgroup limit so another run can be compared honestly. The 128-byte layout keeps the barcode at the start for sparse lookup, but the full scan still touches all 64 MB. The gate budget therefore uses a **128 MiB limit with headroom**, not 32 MiB, for this list; `madvise` helps describe access patterns but cannot make a 64 MB working set fit into 32 MB.
