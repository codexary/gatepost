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
printf "cpu.weight="; cat /sys/fs/cgroup/cpu.weight
printf "cpu.max="; cat /sys/fs/cgroup/cpu.max
python3 tools/gen_tickets.py 5000 /tmp/sync-tickets.txt
build/release/scan_latency build/release/gated /tmp/sync-tickets.txt /tmp/sync-inline.log 5000 inline
build/release/scan_latency build/release/gated /tmp/sync-tickets.txt /tmp/sync-background.log 5000 background
printf "cpu.stat after runs:\n"; cat /sys/fs/cgroup/cpu.stat
'
