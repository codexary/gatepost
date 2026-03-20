#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
revision=$(git log --format=%H --grep='supervise scanner reader with unsafe signal diagnostics' -1)
if [ -z "$revision" ]; then echo 'first supervisor commit not found' >&2; exit 1; fi
mkdir -p build/unsafe-signal-handler
git show "$revision:gated/main.c" > build/unsafe-signal-handler/main.c
cc -std=c17 -g -Ilibgate -Igated build/unsafe-signal-handler/main.c gated/device.c libgate/tickets.c \
    -o build/unsafe-signal-handler/gated
python3 tools/gen_tickets.py 1 build/unsafe-signal-handler/tickets.txt
printf 'GP-000000000000\n' | timeout 3 build/unsafe-signal-handler/gated \
    build/unsafe-signal-handler/tickets.txt | tee build/unsafe-signal-handler/output.txt
grep 'signal 17 received' build/unsafe-signal-handler/output.txt
grep -n 'printf("signal %d received' build/unsafe-signal-handler/main.c
