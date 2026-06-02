#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
./scripts/dev.sh build release
mkdir -p build/ticket-paging
python3 tools/gen_binary_tickets.py build/ticket-paging/stadium.gpb --count 500000
for limit in none 32m; do
  if [ "$limit" = none ]; then
    docker run --rm -v "$PWD:/src" -w /src gatepost-build:current sh -c '
      uname -srm
      cat /sys/fs/cgroup/memory.max
      build/release/page_faults build/ticket-paging/stadium.gpb drop
    ' > "build/ticket-paging/$limit.txt"
  else
    docker run --rm --memory="$limit" -v "$PWD:/src" -w /src gatepost-build:current sh -c '
      uname -srm
      cat /sys/fs/cgroup/memory.max
      build/release/page_faults build/ticket-paging/stadium.gpb drop
    ' > "build/ticket-paging/$limit.txt"
  fi
done
cat build/ticket-paging/none.txt build/ticket-paging/32m.txt
