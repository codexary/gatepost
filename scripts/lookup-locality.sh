#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
./scripts/dev.sh build release
mkdir -p build/lookup-locality
python3 tools/gen_binary_tickets.py build/lookup-locality/stadium.gpb --count 500000
docker run --rm -v "$PWD:/src" -w /src gatepost-build:current sh -c '
  uname -srm
  build/release/lookup_bench build/lookup-locality/stadium.gpb array 50000 30
  build/release/lookup_bench build/lookup-locality/stadium.gpb hash 50000 30
' > build/lookup-locality/timing.txt
for mode in array hash; do
  docker run --rm -v "$PWD:/src" -w /src gatepost-build:current \
    valgrind --tool=cachegrind --cachegrind-out-file="build/lookup-locality/$mode.cg" \
    build/release/lookup_bench build/lookup-locality/stadium.gpb "$mode" 5000 3 \
    > "build/lookup-locality/$mode-cachegrind.txt" 2>&1
done
docker run --rm -v "$PWD:/src" -w /src gatepost-build:current \
  sh -c '
    cg_annotate --show=Dr,D1mr,DLmr build/lookup-locality/array.cg | grep -E "array_find|PROGRAM TOTALS"
    cg_annotate --show=Dr,D1mr,DLmr build/lookup-locality/hash.cg | grep -E "hash_find|PROGRAM TOTALS"
  ' \
  > build/lookup-locality/annotate.txt
docker run --rm -v "$PWD:/src" -w /src gatepost-build:current \
  perf stat -e dTLB-load-misses,cache-misses -- true > build/lookup-locality/perf.txt 2>&1 || true
cat build/lookup-locality/timing.txt build/lookup-locality/annotate.txt build/lookup-locality/perf.txt
