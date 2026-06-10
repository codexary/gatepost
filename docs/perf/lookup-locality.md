English | [简体中文](lookup-locality.zh-CN.md)

# Lookup locality

`scripts/lookup-locality.sh` generates the same 500,000 synthetic tickets for both lookups. The array path binary-searches the 128-byte sorted records in the read-only map. The open-addressing path stores 8-byte hash/index slots at a load factor below 0.5 and a separate 32-byte key array; the record array remains mapped. The index uses about 24 MiB for 500,000 tickets. Both modes build that index before timing so Cachegrind's whole-process totals have the same setup. The benchmark uses a fixed xorshift seed, 50% hits and 50% misses, one warm-up repetition, then 30 repetitions of 50,000 lookups; percentiles are **per-repetition ns per lookup**, not percentiles of individual calls. Checksums matched.

On arm64 LinuxKit kernel `7.0.14-linuxkit`, release build in the build container:

| Lookup | p50 ns | p95 ns | p99 ns | Cachegrind D1 misses | Cachegrind LLd misses |
| --- | ---: | ---: | ---: | ---: | ---: |
| Sorted record array | 246.7 | 346.6 | 384.5 | 1,925,844 | 1,866,711 |
| Compact hash index | 146.6 | 345.1 | 356.2 | 1,813,784 | 1,807,476 |

The hash path's median is about 40.6% lower, and Cachegrind reports about 5.8% fewer D1 misses for the whole benchmark process with shared setup. Cachegrind on this arm64 container warned that it could not auto-detect the cache and used defaults; these are simulated cache counts, not hardware counters. `perf stat -e dTLB-load-misses,cache-misses` was denied permission, so **hardware TLB misses were not measured**. The access pattern gives the hash index a smaller lookup working set, but that is an inference, not a measured TLB result.

`gated` now builds and uses the compact index for `.gpb` files. A 128 MiB-limited container completed an admission, duplicate rejection and unknown-ticket rejection. Index construction time and peak cgroup memory were not measured, so the 128 MiB limit is a lab choice that needs device validation; the lookup latency result alone does not justify a tighter limit. The sorted-record path stays available in `libgate` for fallback and comparison.
