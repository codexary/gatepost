English | [简体中文](ticket-memory.zh-CN.md)

# Ticket-store memory during reloads

The synthetic 30,000-ticket churn run cycles through 30,000, 10,000 and 20,000 tickets. `tools/memory_churn.c` reads `VmRSS` from `/proc/self/status` and glibc `mallinfo2` after each reload. Its `arena_kb` column is the glibc heap arena size, not the new ticket arena. The allocator can retain freed pages, so `free_kb` does not represent a leak.

In the first per-barcode version (`feat(gated): allocate barcode records during ticket reload`), each barcode is separately allocated and `gate_store_free` drops the array without freeing its barcodes. LeakSanitizer reported **76 bytes in 13 allocations** from `gate_store_load` in `test_tickets`. Memcheck independently reported **76 bytes in 13 definitely lost blocks**. After the missing free loop was added, Memcheck reported **0 bytes in 0 blocks** and the ASan test suite passed. To reproduce both reports, check out `test(gated): reproduce reload leak with LSan and Memcheck` and run `sh scripts/ticket-leaks.sh`.

In one experiment, the individual-allocation version with the leak fixed and the version with one barcode arena per list each ran `memory_churn 21 30000` for 21 reload cycles. Both used the same tool and container image on Docker Desktop on an Apple silicon host (Linux `7.0.14-linuxkit`, aarch64, glibc 2.36). Cycles 0–3 loaded 30,000, 10,000, 20,000 and 30,000 tickets respectively, with these results in kB:

| Allocation strategy | RSS (cycles 0, 1, 2, 3) | glibc free space (cycles 0, 1, 2, 3) |
| --- | --- | --- |
| Individual allocations, leak fixed | 2696, 2696, 2852, 3640 | 15, 1050, 756, 1234 |
| One barcode arena per list | 2216, 1592, 1892, 2832 | 126, 125, 128, 756 |

These are separate runs of the two versions in the same environment, comparing the same cycles and ticket counts; RSS still varies with the machine and allocator state. These samples were taken after each reload and do not measure peak reload memory. The new list builds fully before replacing the old one, so both lists occupy memory during a reload.

For a 512 MiB device, the operating system, scanner, logging and other services need an explicit reserve. Our planning budget is 256 MiB for those consumers, 128 MiB for page cache and transient work, and **128 MiB maximum for `gated`**. This is a planning allocation, not a measured peak guarantee. The arena loader must count both complete lists during reload. For mapped stadium lists, the read-only file pages are reclaimable; the check instead counts old and new admission state and hash indexes plus a 64 MiB reserve, with a separate 128 MiB cap on each mapped file. The 128 MiB container reload measurement is in [ticket paging](ticket-paging.md).

The loader reads one bounded file snapshot and checks the 128 MiB budget before allocation. Reload includes the old store in that budget. The old arena contribution is its allocated `file_size + 1`, stored as `arena_bytes`, rather than the sum of barcode string lengths. The latter misses CR LF bytes and can also miss trailing file bytes. A 4 KiB budget test loads 30 CR LF records (1,951 arena bytes) and rejects a 21-record reload: the two arenas and indexes would require 4,112 bytes. The old string-length estimate would have counted 4,081 bytes and incorrectly allowed it.
