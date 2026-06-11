English | [简体中文](ticket-paging.zh-CN.md)

# Stadium ticket paging

`tools/gen_binary_tickets.py` writes **synthetic** sorted records. The v1 file is little-endian: a 32-byte header (`GPST0001` at bytes 0–7, unsigned 64-bit record count at 8–15, unsigned 32-bit record size 128 at 16–19, twelve zero bytes at 20–31), followed by 128-byte records. Each record has a NUL-terminated ASCII barcode in bytes 0–31, a 32-bit flags field in bytes 32–35, and 92 reserved bytes. The records themselves are the sorted index. `gated` opens `.gpb` files read-only with `mmap`; a separate bitset tracks admissions, so the mapped data stays immutable. A reload maps and validates the new file, carries admission bits by barcode, then retires the old map. Invalid or unsorted records are refused.

`scripts/ticket-paging.sh` generates 500,000 records, **64,000,032 bytes**, then runs `page_faults` in the build image with and without `--memory=32m`. The run used kernel **7.0.14-linuxkit** in an aarch64 Docker Desktop VM on Apple silicon. `getrusage` reports fault deltas for each phase. `posix_fadvise(POSIX_FADV_DONTNEED)` asks the kernel to discard cached file pages before the run; it is advisory and is not a privileged global cache drop. A file already read by another process may remain cached. `MADV_RANDOM` is used for sparse reads and `MADV_SEQUENTIAL` for the full scan.

| Phase | No limit: ms / minor / major | 32 MiB: ms / minor / major |
| --- | ---: | ---: |
| Cold sparse (every 256th record) | 180.347 / 2 / 1954 | 153.651 / 2 / 1954 |
| Steady sparse | 0.042 / 0 / 0 | 0.048 / 0 / 0 |
| First full scan | 88.766 / 995 / 487 | 34.215 / 1004 / 487 |
| Next full scan | 3.068 / 0 / 0 | 27.155 / 560 / 1 |
| Fifth steady full scan | 2.016 / 0 / 0 | 15.277 / 555 / 1 |

The memory-limited full scans repeatedly fault and take several times as long as the unrestricted warm scans. Faults and latency vary with host cache state; the script records the kernel and cgroup limit so another run can be compared honestly. The 128-byte layout keeps the barcode at the start for sparse lookup, but the full scan still touches all 64 MB. The gate budget therefore uses a **128 MiB limit with headroom**, not 32 MiB, for this list; `madvise` helps describe access patterns but cannot make a 64 MB working set fit into 32 MB.

The file mapping is read-only and file-backed. Under pressure the kernel can discard its pages and read them again; the gate must retain its anonymous admission bitset and hash index. The loader therefore caps each mapping at 128 MiB separately and charges old and new bitsets and indexes plus a 64 MiB reserve to the 128 MiB held-memory budget. After installing a replacement, it calls `MADV_DONTNEED` on the old mapping before unmapping it. The advice is not a guarantee about resident pages or latency.

In a separate `docker run --memory=128m` test, `gated` loaded 500,000 tickets, admitted three, and reloaded a same-size replacement after SIGHUP. All three remained admitted and a fresh ticket was accepted. The cgroup reported `memory.max=134217728`, `memory.current` 75,137,024 before and 73,977,856 after, `memory.peak=134217728`, and `oom_kill=0`; the process exited 0. Its minor/major fault counters rose from 1,112/1 to 9,631/6 across generation and reload. The peak touched the limit, so this run demonstrates completion under this kernel and machine, not a margin for every device.

With the later hash index enabled, the same clean-worktree test still completed under 128 MiB and preserved admissions. It recorded `memory.current` 99,528,704 before and 69,681,152 after, `memory.peak=134217728`, `oom_kill=0`, process exit 0, and minor/major faults 7,582/1 before versus 23,760/44 after. The index adds anonymous memory and more faults during construction and reload; these counters include replacement-file generation and do not isolate the reload alone.
