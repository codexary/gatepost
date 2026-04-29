#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
image=gatepost-build:current
docker image inspect "$image" >/dev/null 2>&1 || docker build -f Dockerfile.build -t "$image" .
docker run --rm --cpus=1 --cpu-shares=128 -v "$PWD:/src" -w /src "$image" sh -c '
set -eu
cmake --preset release
cmake --build --preset release
printf "kernel="; uname -r
printf "machine="; uname -m
printf "cpu.weight="; cat /sys/fs/cgroup/cpu.weight
printf "cpu.max="; cat /sys/fs/cgroup/cpu.max
python3 tools/gen_tickets.py 200000 /tmp/sync-tickets.txt
tac /tmp/sync-tickets.txt > /tmp/sync-unsorted.txt
mv /tmp/sync-unsorted.txt /tmp/sync-tickets.txt
printf "list_count=200000 list_order=reverse scan_count=5000 sighup_at=500\n"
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
'
