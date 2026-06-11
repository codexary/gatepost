English | [简体中文](lookup-locality.zh-CN.md)

# Lookup locality

`scripts/lookup-locality.sh` generates the same 500,000 synthetic tickets for both lookups. The array path binary-searches the 128-byte sorted records in the read-only map. The open-addressing path stores 8-byte hash/index slots at a load factor below 0.5 and a separate 32-byte key array; the record array remains mapped. The index uses about 24 MiB for 500,000 tickets. Both modes build that index before timing so Cachegrind's whole-process totals have the same setup. The benchmark uses a fixed xorshift seed, 50% hits and 50% misses, one warm-up repetition, then 30 repetitions of 50,000 lookups; percentiles are **per-repetition ns per lookup**, not percentiles of individual calls. Checksums matched.

On kernel `7.0.14-linuxkit`, an aarch64 Docker Desktop VM on Apple silicon, the release build measured:

| Lookup | p50 ns | p95 ns | p99 ns | Cachegrind D1 misses | Cachegrind LLd misses |
| --- | ---: | ---: | ---: | ---: | ---: |
| Sorted record array | 394.7 | 680.1 | 911.2 | 1,675,389 | 1,615,071 |
| Compact hash index | 291.0 | 359.6 | 377.2 | 1,562,125 | 1,555,886 |

The hash path's median is about 26.3% lower, and Cachegrind reports about 6.8% fewer D1 misses for the whole benchmark process with shared setup. Cachegrind could not auto-detect the arm64 cache and used defaults; these are simulated cache counts, not hardware counters. `perf stat -e dTLB-load-misses,cache-misses` was denied permission, so **hardware TLB misses were not measured**. A smaller lookup working set is an inference from the layout, not a measured TLB result.

`gated` now builds and uses the compact index for both membership checks and admission updates on `.gpb` files. `tools/scan_latency.c` measured 20,000 distinct valid scans through the real daemon, including its scanner reader, pipes, decision path, output and scan log. It omits the hub and physical GPIO. The same synthetic stadium list and release build were used before (binary-search path) and after the index change. Two nearby pairs of runs show the distribution of **individual scan decisions** in microseconds:

| Run | p50 | p90 | p95 | p99 | max |
| --- | ---: | ---: | ---: | ---: | ---: |
| Before, pair 1 | 32.0 | 61.5 | 82.5 | 181.6 | 141467.6 |
| After, pair 1 | 31.5 | 63.3 | 80.4 | 147.6 | 119405.2 |
| Before, pair 2 | 30.2 | 54.1 | 73.2 | 135.6 | 97985.5 |
| After, pair 2 | 31.0 | 61.8 | 77.2 | 128.7 | 106201.3 |

The median improved 1.6% in the first pair and regressed 2.6% in the second. The micro-benchmark gain therefore did not produce a reliable end-to-end median gain in this lab; process scheduling, pipes and output take much of the scan time. The p99 was lower in both pairs, but the maxima vary widely and these are only two runs. An earlier before run had p50 10.6 us, showing that VM conditions can shift the whole distribution. Neither the micro-benchmark nor these scans establishes a hardware-gate or hub-connected gain.

A 128 MiB-limited container also completed a 500,000-ticket same-size reload with admission state preserved, `memory.peak=134217728`, `oom_kill=0` and process exit 0. The index and bitsets are charged to the held-memory budget; file mappings have a separate cap. The peak touched the cgroup limit, so the lab result does not justify a tighter device limit. The sorted-record path stays available in `libgate` for comparison.
