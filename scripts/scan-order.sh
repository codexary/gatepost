#!/bin/sh
# usage: scripts/scan-order.sh [GATED...]
# Sends 20,000 scans in a fixed shuffled order to each gate binary against a 500,000-ticket stadium list,
# with no memory limit, 96 MiB and 64 MiB, three runs each; within a run the binaries take turns, first
# without and then with a reload of the same list after 2,000 scans (reload_scan is the scan that waits
# for it). The gates' own log lines go to build/scan-order/gate-stderr.log. Binaries are paths under the
# repository (default build/release/gated).
set -eu
cd "$(dirname "$0")/.."
[ "$#" -gt 0 ] || set -- build/release/gated
./scripts/dev.sh build release
mkdir -p build/scan-order
: > build/scan-order/gate-stderr.log
python3 tools/gen_binary_tickets.py build/scan-order/stadium.gpb --count 500000
for limit in none 96m 64m; do
  if [ "$limit" = none ]; then memory=; else memory=--memory=$limit; fi
  docker run --rm $memory gatepost-build:current sh -c '
    uname -srm
    printf "memory.max="; cat /sys/fs/cgroup/memory.max
  '
  for run in 1 2 3; do
    for gated in "$@"; do
      for reload in no yes; do
        if [ "$reload" = yes ]; then mode=inline; else mode=; fi
        printf 'limit=%s run=%s gated=%s reload=%s ' "$limit" "$run" "$gated" "$reload"
        docker run --rm $memory -v "$PWD:/src" -w /src gatepost-build:current \
          build/release/scan_latency --shuffle 500000 "$gated" build/scan-order/stadium.gpb \
          /tmp/scan.log 20000 $mode 2>>build/scan-order/gate-stderr.log
      done
    done
  done
done
