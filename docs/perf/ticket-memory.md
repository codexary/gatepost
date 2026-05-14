English | [简体中文](ticket-memory.zh-CN.md)

# Ticket-store memory during reloads

The synthetic 30,000-ticket churn run cycles through 30,000, 10,000 and 20,000 tickets. `tools/memory_churn.c` reads `VmRSS` from `/proc/self/status` and glibc `mallinfo2` after each reload. Its `arena_kb` column is the glibc heap arena size, not the new ticket arena. The allocator can retain freed pages, so `free_kb` does not represent a leak.

Commit `5f6766b` allocates each barcode separately and `gate_store_free` drops the array without freeing its barcodes. LeakSanitizer reported **76 bytes in 13 allocations** from `gate_store_load` in `test_tickets`. Memcheck independently reported **76 bytes in 13 definitely lost blocks**. After `96d16f2` adds the missing free loop, Memcheck reported **0 bytes in 0 blocks** and the ASan test suite passed. To reproduce both reports, check out `test(gated): reproduce reload leak with LSan and Memcheck` and run `sh scripts/ticket-leaks.sh`.

With the leak fixed but individual barcode allocations, the 30,000-ticket points of one container run had RSS **2696, 3892, 4080, 3892 kB** and glibc free space **15, 1750, 1738, 1746 kB**. With one barcode arena per list, RSS was **2216, 3384, 3384, 3384 kB** and glibc free space **126, 1540, 1540, 1540 kB**. The first measurement includes cold allocator behavior, so the later same-size points are the useful comparison. The list builds fully before replacing the old one; peak reload memory includes both lists.

For a 512 MiB device, the operating system, scanner, logging and other services need an explicit reserve. Our planning budget is 256 MiB for those consumers, 128 MiB for page cache and transient work, and **128 MiB maximum for `gated`**. This is a planning allocation, not a measured peak guarantee. The 30,000-ticket result fits comfortably; later paging tests tests the 500,000-ticket file and its actual working set. A deployment must reject lists or refuse reload when the full new list plus the old one would exceed the gate's 128 MiB cgroup limit.

The loader reads one bounded file snapshot and checks the 128 MiB budget before allocation. Reload includes the old store in that budget.
