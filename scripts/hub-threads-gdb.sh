#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 tools/gen_tickets.py 1 /tmp/gatepost-hub-gdb-tickets.txt
build/debug/gate-hub-test /tmp/gatepost-hub-gdb-tickets.txt 18084 pool >/tmp/gatepost-hub-gdb-hub.log 2>&1 &
hub=$!
trap 'kill "$hub" 2>/dev/null || true; wait "$hub" 2>/dev/null || true' EXIT
sleep 1
gdb -q -batch -ex 'set pagination off' -ex 'info threads' -ex 'thread apply all bt' -p "$hub"
