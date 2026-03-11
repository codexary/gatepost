#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/scan-observation
n=${1:-1000}
python3 tools/gen_tickets.py "$n" build/scan-observation/bench-tickets.txt
uname -srm
build/debug/scan_latency build/debug/gated build/scan-observation/bench-tickets.txt \
    build/scan-observation/bench.log "$n"
