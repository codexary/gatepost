# Scan order and memory limits, 2026-06-16

- Run by: Noah Williams
- Commit: `045536b2b1b7fc6447fdcad9d1ef07c09b51d565` (`revert(gated): keep binary search for mapped tickets`)
- Commands, from the repository root: `sh scripts/scan-order.sh build/release/gated build/baseline/gated`; with `build/baseline/gated` built from the release preset of the previous milestone (`37e7c482`)
- Environment: Docker Desktop on an Apple silicon host
- Output: the output of `sh scripts/scan-order.sh` after the revert.

The `uname` output lines and build progress lines are left out.
省去 `uname` 输出行和编译进度行。

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Release"

-- The C compiler identification is GNU 12.2.0
-- Detecting C compiler ABI info
-- Detecting C compiler ABI info - done
-- Check for working C compiler: /usr/bin/cc - skipped
-- Detecting C compile features
-- Detecting C compile features - done
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD
-- Performing Test CMAKE_HAVE_LIBC_PTHREAD - Success
-- Found Threads: TRUE
-- Found Python3: /usr/bin/python3.11 (found version "3.11.2") found components: Interpreter
-- Configuring done (0.3s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/release
memory.max=max
limit=none run=1 gated=build/release/gated reload=no n=20000 unit=us min=10.6 p50=30.7 p90=41.7 p95=63.6 p99=131.8 max=56106.2 first=56106.2
limit=none run=1 gated=build/release/gated reload=yes n=20000 unit=us min=9.7 p50=32.5 p90=60.9 p95=76.7 p99=134.4 max=56131.5 first=56131.5 reload_scan=54899.2
limit=none run=1 gated=build/baseline/gated reload=no n=20000 unit=us min=10.0 p50=29.4 p90=40.0 p95=64.0 p99=129.1 max=60317.4 first=60317.4
limit=none run=1 gated=build/baseline/gated reload=yes n=20000 unit=us min=9.9 p50=31.1 p90=50.3 p95=69.0 p99=134.4 max=62180.9 first=59820.4 reload_scan=62180.9
limit=none run=2 gated=build/release/gated reload=no n=20000 unit=us min=10.1 p50=32.0 p90=42.5 p95=65.1 p99=125.1 max=62791.3 first=62791.3
limit=none run=2 gated=build/release/gated reload=yes n=20000 unit=us min=10.4 p50=31.7 p90=48.0 p95=70.8 p99=142.1 max=57823.5 first=57823.5 reload_scan=49315.9
limit=none run=2 gated=build/baseline/gated reload=no n=20000 unit=us min=10.0 p50=32.1 p90=59.7 p95=74.2 p99=135.1 max=57500.7 first=57500.7
limit=none run=2 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.2 p50=29.7 p90=39.4 p95=60.1 p99=134.2 max=70693.5 first=70693.5 reload_scan=48255.0
limit=none run=3 gated=build/release/gated reload=no n=20000 unit=us min=10.2 p50=31.7 p90=56.4 p95=77.9 p99=166.1 max=64908.8 first=64908.8
limit=none run=3 gated=build/release/gated reload=yes n=20000 unit=us min=10.0 p50=30.7 p90=46.7 p95=64.6 p99=126.5 max=59028.6 first=59028.6 reload_scan=50830.2
limit=none run=3 gated=build/baseline/gated reload=no n=20000 unit=us min=10.6 p50=29.9 p90=39.8 p95=61.5 p99=123.1 max=69691.7 first=69691.7
limit=none run=3 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.0 p50=31.6 p90=59.6 p95=73.5 p99=126.2 max=58703.7 first=58703.7 reload_scan=48245.5
memory.max=100663296
limit=96m run=1 gated=build/release/gated reload=no n=20000 unit=us min=10.7 p50=30.1 p90=44.3 p95=65.9 p99=122.2 max=51245.9 first=51245.9
limit=96m run=1 gated=build/release/gated reload=yes n=20000 unit=us min=10.0 p50=30.9 p90=52.2 p95=70.0 p99=140.9 max=66536.3 first=66536.3 reload_scan=60373.5
limit=96m run=1 gated=build/baseline/gated reload=no n=20000 unit=us min=9.8 p50=31.3 p90=40.0 p95=63.4 p99=130.8 max=53227.2 first=53227.2
limit=96m run=1 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.3 p50=44.2 p90=72.1 p95=85.4 p99=147.5 max=58042.2 first=58042.2 reload_scan=48874.3
limit=96m run=2 gated=build/release/gated reload=no n=20000 unit=us min=10.0 p50=31.8 p90=65.1 p95=85.8 p99=235.1 max=60915.2 first=60915.2
limit=96m run=2 gated=build/release/gated reload=yes n=20000 unit=us min=10.1 p50=31.0 p90=49.8 p95=70.7 p99=155.0 max=53820.5 first=53820.5 reload_scan=48045.9
limit=96m run=2 gated=build/baseline/gated reload=no n=20000 unit=us min=10.3 p50=29.2 p90=45.7 p95=70.0 p99=147.7 max=59217.5 first=59217.5
limit=96m run=2 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.3 p50=29.0 p90=40.8 p95=62.0 p99=124.5 max=74501.1 first=74501.1 reload_scan=48397.5
limit=96m run=3 gated=build/release/gated reload=no n=20000 unit=us min=10.0 p50=30.2 p90=45.0 p95=68.6 p99=137.3 max=58316.0 first=58316.0
limit=96m run=3 gated=build/release/gated reload=yes n=20000 unit=us min=9.6 p50=32.5 p90=54.7 p95=67.2 p99=119.9 max=76605.1 first=47716.8 reload_scan=76605.1
limit=96m run=3 gated=build/baseline/gated reload=no n=20000 unit=us min=10.4 p50=30.2 p90=46.1 p95=68.1 p99=125.9 max=53198.0 first=53198.0
limit=96m run=3 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.0 p50=31.5 p90=49.3 p95=65.1 p99=130.5 max=80731.4 first=50991.1 reload_scan=80731.4
memory.max=67108864
limit=64m run=1 gated=build/release/gated reload=no n=20000 unit=us min=10.0 p50=31.6 p90=47.3 p95=69.9 p99=142.2 max=48420.3 first=48420.3
limit=64m run=1 gated=build/release/gated reload=yes n=20000 unit=us min=11.3 p50=31.5 p90=48.6 p95=70.0 p99=159.3 max=76386.5 first=76386.5 reload_scan=51589.1
limit=64m run=1 gated=build/baseline/gated reload=no n=20000 unit=us min=10.2 p50=34.1 p90=66.4 p95=84.6 p99=158.5 max=76300.9 first=76300.9
limit=64m run=1 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.2 p50=32.0 p90=57.5 p95=73.1 p99=132.7 max=58888.7 first=58888.7 reload_scan=47062.8
limit=64m run=2 gated=build/release/gated reload=no n=20000 unit=us min=10.6 p50=32.7 p90=46.1 p95=68.1 p99=140.5 max=59854.2 first=59854.2
limit=64m run=2 gated=build/release/gated reload=yes n=20000 unit=us min=9.8 p50=33.0 p90=46.5 p95=70.0 p99=145.8 max=57302.7 first=57302.7 reload_scan=51952.8
limit=64m run=2 gated=build/baseline/gated reload=no n=20000 unit=us min=10.4 p50=34.0 p90=44.4 p95=67.2 p99=136.5 max=55417.1 first=55417.1
limit=64m run=2 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.3 p50=34.2 p90=57.2 p95=71.6 p99=139.2 max=64868.5 first=64868.5 reload_scan=51079.9
limit=64m run=3 gated=build/release/gated reload=no n=20000 unit=us min=9.9 p50=33.2 p90=50.4 p95=66.4 p99=133.0 max=70182.8 first=70182.8
limit=64m run=3 gated=build/release/gated reload=yes n=20000 unit=us min=11.7 p50=35.7 p90=56.0 p95=85.1 p99=191.7 max=99208.8 first=54421.0 reload_scan=99208.8
limit=64m run=3 gated=build/baseline/gated reload=no n=20000 unit=us min=9.9 p50=33.2 p90=48.3 p95=68.0 p99=130.3 max=62940.4 first=62940.4
limit=64m run=3 gated=build/baseline/gated reload=yes n=20000 unit=us min=9.4 p50=33.5 p90=51.8 p95=69.4 p99=130.7 max=60493.7 first=60493.7 reload_scan=33266.5
```
