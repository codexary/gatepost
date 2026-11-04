# Scan order and memory limits, 2026-06-12

- Run by: Noah Williams
- Commit: `a637a832729523a6cd17bfe970f6ae6b394b02b2` (`perf(tools): scan tickets in a fixed shuffled order`)
- Commands, from the repository root: `sh scripts/scan-order.sh build/release/gated build/baseline/gated`; with `build/baseline/gated` built from the release preset of the previous milestone (`37e7c482`)
- Environment: Docker Desktop on an Apple silicon host
- Output: the output of `sh scripts/scan-order.sh`.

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
-- Configuring done (0.2s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/release
memory.max=max
limit=none run=1 gated=build/release/gated reload=no n=20000 unit=us min=10.1 p50=31.3 p90=42.0 p95=60.8 p99=125.8 max=87844.7 first=87844.7
limit=none run=1 gated=build/release/gated reload=yes n=20000 unit=us min=9.2 p50=30.3 p90=51.4 p95=64.5 p99=112.3 max=102394.2 first=75294.7 reload_scan=102394.2
limit=none run=1 gated=build/baseline/gated reload=no n=20000 unit=us min=10.2 p50=31.9 p90=49.8 p95=70.4 p99=138.2 max=55773.7 first=55773.7
limit=none run=1 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.7 p50=30.4 p90=43.1 p95=65.0 p99=123.2 max=54314.1 first=54314.1 reload_scan=47919.7
limit=none run=2 gated=build/release/gated reload=no n=20000 unit=us min=9.7 p50=30.1 p90=40.0 p95=58.2 p99=105.8 max=84907.2 first=84907.2
limit=none run=2 gated=build/release/gated reload=yes n=20000 unit=us min=9.8 p50=32.1 p90=40.3 p95=57.8 p99=130.0 max=74963.7 first=74963.7 reload_scan=65867.5
limit=none run=2 gated=build/baseline/gated reload=no n=20000 unit=us min=9.4 p50=32.5 p90=59.2 p95=78.0 p99=151.9 max=63929.8 first=63929.8
limit=none run=2 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.1 p50=30.2 p90=49.2 p95=67.2 p99=128.6 max=57052.1 first=57052.1 reload_scan=50291.8
limit=none run=3 gated=build/release/gated reload=no n=20000 unit=us min=9.8 p50=31.7 p90=46.0 p95=64.4 p99=118.6 max=83369.3 first=83369.3
limit=none run=3 gated=build/release/gated reload=yes n=20000 unit=us min=11.5 p50=29.4 p90=39.4 p95=61.1 p99=119.7 max=83966.5 first=83966.5 reload_scan=62701.3
limit=none run=3 gated=build/baseline/gated reload=no n=20000 unit=us min=10.8 p50=31.9 p90=51.8 p95=73.8 p99=142.9 max=51744.5 first=51744.5
limit=none run=3 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.4 p50=32.6 p90=60.9 p95=76.7 p99=148.7 max=51090.6 first=51090.6 reload_scan=50388.1
memory.max=100663296
limit=96m run=1 gated=build/release/gated reload=no n=20000 unit=us min=9.7 p50=29.6 p90=47.9 p95=64.5 p99=113.7 max=101511.8 first=101511.8
limit=96m run=1 gated=build/release/gated reload=yes n=20000 unit=us min=10.5 p50=29.0 p90=39.8 p95=60.1 p99=114.2 max=111316.6 first=81098.9 reload_scan=111316.6
limit=96m run=1 gated=build/baseline/gated reload=no n=20000 unit=us min=9.7 p50=29.1 p90=40.4 p95=62.0 p99=121.5 max=67809.6 first=67809.6
limit=96m run=1 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.8 p50=30.0 p90=50.3 p95=70.0 p99=141.2 max=61518.3 first=61518.3 reload_scan=47924.4
limit=96m run=2 gated=build/release/gated reload=no n=20000 unit=us min=9.5 p50=30.1 p90=51.7 p95=67.2 p99=129.5 max=108887.7 first=108887.7
limit=96m run=2 gated=build/release/gated reload=yes n=20000 unit=us min=10.0 p50=29.5 p90=51.2 p95=66.5 p99=120.8 max=97266.1 first=71809.9 reload_scan=97266.1
limit=96m run=2 gated=build/baseline/gated reload=no n=20000 unit=us min=10.9 p50=29.8 p90=45.2 p95=64.9 p99=118.0 max=58229.7 first=58229.7
limit=96m run=2 gated=build/baseline/gated reload=yes n=20000 unit=us min=9.8 p50=29.0 p90=42.0 p95=64.3 p99=124.8 max=60503.9 first=60503.9 reload_scan=47906.5
limit=96m run=3 gated=build/release/gated reload=no n=20000 unit=us min=9.8 p50=28.6 p90=40.4 p95=58.8 p99=101.5 max=83293.5 first=83293.5
limit=96m run=3 gated=build/release/gated reload=yes n=20000 unit=us min=9.1 p50=30.0 p90=55.9 p95=70.1 p99=125.1 max=130010.6 first=74229.8 reload_scan=130010.6
limit=96m run=3 gated=build/baseline/gated reload=no n=20000 unit=us min=10.5 p50=30.5 p90=51.8 p95=69.7 p99=122.3 max=61002.6 first=61002.6
limit=96m run=3 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.0 p50=29.4 p90=46.2 p95=67.4 p99=132.2 max=53935.5 first=53935.5 reload_scan=49051.5
memory.max=67108864
limit=64m run=1 gated=build/release/gated reload=no n=20000 unit=us min=22.2 p50=28.8 p90=37.9 p95=61.2 p99=84.0 max=186207.2 first=186207.2
limit=64m run=1 gated=build/release/gated reload=yes n=20000 unit=us min=10.0 p50=35.0 p90=88.0 p95=99.9 p99=146.6 max=210354.1 first=141418.8 reload_scan=210354.1
limit=64m run=1 gated=build/baseline/gated reload=no n=20000 unit=us min=10.0 p50=29.5 p90=47.0 p95=66.5 p99=146.1 max=65594.9 first=65594.9
limit=64m run=1 gated=build/baseline/gated reload=yes n=20000 unit=us min=11.1 p50=29.8 p90=39.2 p95=63.7 p99=134.2 max=58965.4 first=58965.4 reload_scan=48628.0
limit=64m run=2 gated=build/release/gated reload=no n=20000 unit=us min=22.9 p50=29.6 p90=40.4 p95=64.1 p99=77.7 max=198099.0 first=198099.0
limit=64m run=2 gated=build/release/gated reload=yes n=20000 unit=us min=10.2 p50=32.0 p90=86.0 p95=95.8 p99=137.2 max=172983.8 first=148496.0 reload_scan=172983.8
limit=64m run=2 gated=build/baseline/gated reload=no n=20000 unit=us min=9.7 p50=31.7 p90=57.2 p95=75.0 p99=153.8 max=57324.1 first=57324.1
limit=64m run=2 gated=build/baseline/gated reload=yes n=20000 unit=us min=11.5 p50=30.3 p90=46.5 p95=66.7 p99=127.1 max=89140.5 first=56055.9 reload_scan=89140.5
limit=64m run=3 gated=build/release/gated reload=no n=20000 unit=us min=9.9 p50=28.8 p90=37.7 p95=50.7 p99=93.1 max=154228.5 first=154228.5
limit=64m run=3 gated=build/release/gated reload=yes n=20000 unit=us min=10.1 p50=31.7 p90=73.0 p95=94.8 p99=120.2 max=204456.8 first=144774.7 reload_scan=204456.8
limit=64m run=3 gated=build/baseline/gated reload=no n=20000 unit=us min=9.8 p50=32.0 p90=61.7 p95=77.3 p99=134.9 max=49039.7 first=49039.7
limit=64m run=3 gated=build/baseline/gated reload=yes n=20000 unit=us min=10.3 p50=31.5 p90=57.5 p95=82.1 p99=169.4 max=69659.4 first=54026.1 reload_scan=69659.4
```
