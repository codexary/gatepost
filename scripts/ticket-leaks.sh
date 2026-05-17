#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
./scripts/dev.sh build asan
./scripts/dev.sh build debug
mkdir -p build/ticket-leaks
docker run --rm -v "$PWD:/src" -w /src gatepost-build:current \
  sh -c 'ASAN_OPTIONS=detect_leaks=1 build/asan/test_tickets' \
  > build/ticket-leaks/lsan.txt 2>&1 || true
docker run --rm -v "$PWD:/src" -w /src gatepost-build:current \
  valgrind --leak-check=full --show-leak-kinds=all --error-exitcode=99 \
  build/debug/test_tickets > build/ticket-leaks/memcheck.txt 2>&1 || true
cat build/ticket-leaks/lsan.txt build/ticket-leaks/memcheck.txt
