English | [简体中文](lookup-locality.zh-CN.md)

# Lookup locality

`scripts/lookup-locality.sh` generates the same 500,000 synthetic tickets for both lookups. The array path binary-searches the 128-byte sorted records in the read-only map. The open-addressing path stores 8-byte hash/index slots at a load factor below 0.5 and a separate 32-byte key array; the record array remains mapped. The index uses about 24 MiB for 500,000 tickets. Both modes build that index before timing so Cachegrind's whole-process totals have the same setup. The benchmark uses a fixed xorshift seed, 50% hits and 50% misses, one warm-up repetition, then 30 repetitions of 50,000 lookups; percentiles are **per-repetition ns per lookup**, not percentiles of individual calls. Checksums matched.

On kernel `7.0.14-linuxkit`, an aarch64 Docker Desktop VM on Apple silicon, three runs of the release build measured (lowest to highest; the Cachegrind counts were the same in every run):

| Lookup | p50 ns | p95 ns | p99 ns | Cachegrind D1 misses | Cachegrind LLd misses |
| --- | ---: | ---: | ---: | ---: | ---: |
| Sorted record array | 167.3–203.4 | 325.2–340.9 | 334.8–358.5 | 1,674,392 | 1,615,044 |
| Compact hash index | 82.1–105.0 | 98.8–148.2 | 102.0–152.1 | 1,562,123 | 1,555,876 |

In each run the hash path's median is about half the array's (48.4–51.9% lower), and Cachegrind reports about 6.7% fewer D1 misses for the whole benchmark process with shared setup. Cachegrind could not auto-detect the arm64 cache and used defaults; these are simulated cache counts, not hardware counters. `perf stat -e dTLB-load-misses,cache-misses` was denied permission, so **hardware TLB misses were not measured**. A smaller lookup working set is an inference from the layout, not a measured TLB result.

`gated` now builds and uses the compact index for both membership checks and admission updates on `.gpb` files. `tools/scan_latency.c` sends 20,000 distinct valid scans through the real daemon and times each from send to decision, including its scanner reader, pipes, decision path, output and scan log; it omits the hub and physical GPIO. It used to send tickets in list order, so successive binary searches touched neighbouring records and pages, the most favourable case for the sorted array; arrivals at a gate have no such order. `--shuffle 500000` sends ticket `(i × 7919) mod 500000` instead, a fixed permutation.

`scripts/scan-order.sh build/release/gated build/baseline/gated` measures both binaries in turn: `build/baseline/gated` is the release `gated` from before the index (the commit before `perf(gated): use measured hash index for mapped tickets`), built with `./scripts/dev.sh build release` in a worktree of that commit and copied in. The script runs three times each with no memory limit, `--memory=96m` and `--memory=64m`, prints the kernel and `memory.max` from a container with the same options at the start of each limit, and measures each run without a reload and then with one `SIGHUP` reloading the same list before the 2,001st scan. Kernel `7.0.14-linuxkit` (aarch64). Microseconds; the table gives the lowest to highest of the three runs:

| Limit | Lookup | p50 | p99 | First scan (ms) |
| --- | --- | ---: | ---: | ---: |
| none | index | 30.1–31.7 | 105.8–125.8 | 83.4–87.8 |
| none | binary search | 31.9–32.5 | 138.2–151.9 | 51.7–63.9 |
| 96 MiB | index | 28.6–30.1 | 101.5–129.5 | 83.3–108.9 |
| 96 MiB | binary search | 29.1–30.5 | 118.0–122.3 | 58.2–67.8 |
| 64 MiB | index | 28.8–29.6 | 77.7–93.1 | 154.2–198.1 |
| 64 MiB | binary search | 29.5–32.0 | 134.9–153.8 | 49.0–65.6 |

The medians do not differ. The p99 is lower with the index in 8 of the 9 paired runs, by 7.8–76.1 microseconds; one 96 MiB pair goes the other way. In all 18 runs without a reload the maximum is the first scan, which waits for the gate to load its list; the two versions' `gated/` and `libgate/` differ only by the index, so the index version's longer load is the index build and its allocations.

With a reload, the scan sent right after `SIGHUP` (`reload_scan`) waits for the list to be reopened and validated, and in the index version for the index to be rebuilt in the scan loop:

| Limit | Index: `reload_scan` (ms) | Binary search: `reload_scan` (ms) |
| --- | ---: | ---: |
| none | 62.7–102.4 | 47.9–50.4 |
| 96 MiB | 97.3–130.0 | 47.9–49.1 |
| 64 MiB | 173.0–210.4 | 48.6–89.1 |

Computed from the code, the index for 500,000 tickets holds `1,048,576 × 8 + 500,000 × 32 = 24,388,608` bytes, and a same-size reload holds two. The index saves tens of microseconds in the tail, which nobody at a gate notices; it adds tens to a hundred-odd milliseconds to every load and reload and holds that memory.

A 128 MiB-limited container also completed a 500,000-ticket same-size reload with admission state preserved, `memory.peak=134217728`, `oom_kill=0` and process exit 0. The index and bitsets are charged to the held-memory budget; file mappings have a separate cap. The peak touched the cgroup limit, so the lab result does not justify a tighter device limit. The sorted-record path stays available in `libgate` for comparison.
