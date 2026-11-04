# Ticket sync latency under a CPU quota and on one core, 2026-05-01

- Run by: Noah Williams
- Commit: `77dc8c3f826254a385d99fa6600ac8087ae363b9` (`docs(adr): run ticket sync in a lower-priority child`)
- Commands, from the repository root: `sh scripts/sync-latency.sh quota`, then `sh scripts/sync-latency.sh one-core`
- Output: First block: the output of `sh scripts/sync-latency.sh quota`. Second block: the output of `sh scripts/sync-latency.sh one-core`.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Release"

-- Configuring done (0.0s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/release
ninja: no work to do.
kernel=6.8.0-151-generic
machine=aarch64
nproc=6
cpuset.cpus.effective=0-5
cpu.weight=21
cpu.max=100000 100000
list_count=200000 list_order=reverse scan_count=5000 sighup_at=500
level=INFO event=ticket_sync state=inline_started
level=INFO event=ticket_sync state=inline_complete rebuild_us=19343 install_us=18639
n=5000 unit=us min=33.2 p50=39.9 p90=51.2 p95=54.9 p99=61.9 max=38050.1
child_pid=53 child_nice=10 child_state=R child_comm=(gated)
level=INFO event=ticket_sync state=child_started pid=53
level=INFO event=ticket_sync state=background_complete install_us=31997
n=5000 unit=us min=33.3 p50=38.7 p90=48.0 p95=52.1 p99=60.0 max=32037.0
cpu.stat after runs:
usage_usec 509376
user_usec 268932
system_usec 240443
core_sched.force_idle_usec 0
nr_periods 6
nr_throttled 1
throttled_usec 12267
nr_bursts 0
burst_usec 0
```

```text
Preset CMake variables:

  CMAKE_BUILD_TYPE="Release"

-- Configuring done (0.0s)
-- Generating done (0.0s)
-- Build files have been written to: /src/build/release
ninja: no work to do.
kernel=6.8.0-151-generic
machine=aarch64
nproc=1
cpuset.cpus.effective=0
cpu.weight=100
cpu.max=max 100000
list_count=200000 list_order=reverse scan_count=5000 sighup_at=500
cpu.stat before runs:
usage_usec 124955
user_usec 90967
system_usec 33987
core_sched.force_idle_usec 0
nr_periods 0
nr_throttled 0
throttled_usec 0
nr_bursts 0
burst_usec 0
run=1 mode=inline n=5000 unit=us min=9.0 p50=9.5 p90=10.0 p95=10.2 p99=13.8 max=38306.5
run=1 mode=background n=5000 unit=us min=9.1 p50=9.6 p90=10.2 p95=11.2 p99=16.0 max=14948.7
run=2 mode=inline n=5000 unit=us min=8.9 p50=9.8 p90=10.7 p95=11.2 p99=14.7 max=38243.7
run=2 mode=background n=5000 unit=us min=8.9 p50=9.6 p90=10.0 p95=11.0 p99=15.2 max=14887.3
run=3 mode=inline n=5000 unit=us min=8.9 p50=9.5 p90=10.0 p95=10.2 p99=14.2 max=36950.2
run=3 mode=background n=5000 unit=us min=8.9 p50=9.6 p90=10.4 p95=11.8 p99=14.7 max=15354.0
run=4 mode=inline n=5000 unit=us min=9.0 p50=9.5 p90=10.1 p95=10.3 p99=14.3 max=38399.5
run=4 mode=background n=5000 unit=us min=8.9 p50=9.6 p90=9.8 p95=10.3 p99=14.0 max=14421.7
run=5 mode=inline n=5000 unit=us min=8.9 p50=9.4 p90=10.0 p95=10.1 p99=13.8 max=36935.6
run=5 mode=background n=5000 unit=us min=9.2 p50=9.7 p90=10.4 p95=11.5 p99=16.2 max=15026.5
cpu.stat after runs:
usage_usec 1065165
user_usec 568554
system_usec 496611
core_sched.force_idle_usec 0
nr_periods 0
nr_throttled 0
throttled_usec 0
nr_bursts 0
burst_usec 0
child_pid=89 child_nice=10 child_state=R child_comm=(gated)
```
