#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
image=gatepost-build:current
mode=${1:-quota}
case "$mode" in
    quota) cpu_args='--cpus=1 --cpu-shares=128' ;;
    one-core) cpu_args='--cpuset-cpus=0' ;;
    *) echo 'usage: sh scripts/sync-latency.sh [quota|one-core]' >&2; exit 2 ;;
esac
docker image inspect "$image" >/dev/null 2>&1 || docker build -f Dockerfile.build -t "$image" .
# The mode selects fixed Docker arguments, not user-provided shell text.
# shellcheck disable=SC2086
docker run --rm $cpu_args -v "$PWD:/src" -w /src "$image" sh -c '
set -eu
cmake --preset release
cmake --build --preset release
printf "kernel="; uname -r
printf "machine="; uname -m
printf "nproc="; nproc
printf "cpuset.cpus.effective="; cat /sys/fs/cgroup/cpuset.cpus.effective
printf "cpu.weight="; cat /sys/fs/cgroup/cpu.weight
printf "cpu.max="; cat /sys/fs/cgroup/cpu.max
python3 tools/gen_tickets.py 200000 /tmp/sync-tickets.txt
tac /tmp/sync-tickets.txt > /tmp/sync-unsorted.txt
mv /tmp/sync-unsorted.txt /tmp/sync-tickets.txt
printf "list_count=200000 list_order=reverse scan_count=5000 sighup_at=500\n"
if [ "$1" = one-core ]; then
    printf "cpu.stat before runs:\n"; cat /sys/fs/cgroup/cpu.stat
    for round in 1 2 3 4 5; do
        for run_mode in inline background; do
            build/release/scan_latency build/release/gated /tmp/sync-tickets.txt \
                "/tmp/sync-$run_mode-$round.log" 5000 "$run_mode" \
                > "/tmp/sync-$run_mode-$round.out" 2> "/tmp/sync-$run_mode-$round.err"
            printf "run=%s mode=%s " "$round" "$run_mode"
            cat "/tmp/sync-$run_mode-$round.out"
        done
    done
    printf "cpu.stat after runs:\n"; cat /sys/fs/cgroup/cpu.stat
    # Poll only in this separate, unmeasured run.
    build/release/scan_latency build/release/gated /tmp/sync-tickets.txt \
        /tmp/sync-observe.log 5000 background > /tmp/sync-observe.out \
        2> /tmp/sync-observe.err &
    runner=$!
    observed=0
    for attempt in $(seq 1 500); do
        pid=$(sed -n "s/.*state=child_started pid=\\([0-9]*\\).*/\\1/p" \
            /tmp/sync-observe.err | head -1)
        if [ -n "$pid" ] && [ -r "/proc/$pid/stat" ]; then
            awk "{print \"child_pid=\" \$1 \" child_nice=\" \$19 \
                 \" child_state=\" \$3 \" child_comm=\" \$2}" \
                "/proc/$pid/stat"
            observed=1
            break
        fi
        if ! kill -0 "$runner" 2>/dev/null; then break; fi
        sleep 0.01
    done
    wait "$runner"
    if [ "$observed" -eq 0 ]; then echo "child_nice=unobserved"; fi
    exit 0
fi
build/release/scan_latency build/release/gated /tmp/sync-tickets.txt \
    /tmp/sync-inline.log 5000 inline
build/release/scan_latency build/release/gated /tmp/sync-tickets.txt \
    /tmp/sync-background.log 5000 background > /tmp/sync-background.out \
    2> /tmp/sync-background.err &
runner=$!
observed=0
for attempt in $(seq 1 500); do
    pid=$(sed -n "s/.*state=child_started pid=\\([0-9]*\\).*/\\1/p" \
        /tmp/sync-background.err | head -1)
    if [ -n "$pid" ] && [ -r "/proc/$pid/stat" ]; then
        awk "{print \"child_pid=\" \$1 \" child_nice=\" \$19 \
             \" child_state=\" \$3 \" child_comm=\" \$2}" \
            "/proc/$pid/stat"
        observed=1
        break
    fi
    if ! kill -0 "$runner" 2>/dev/null; then break; fi
    sleep 0.01
done
wait "$runner"
cat /tmp/sync-background.err
cat /tmp/sync-background.out
if [ "$observed" -eq 0 ]; then echo "child_nice=unobserved"; fi
printf "cpu.stat after runs:\n"; cat /sys/fs/cgroup/cpu.stat
' sh "$mode"
