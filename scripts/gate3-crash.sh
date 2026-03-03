#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/gate3-crash
python3 tools/gen_tickets.py 10 build/gate3-crash/tickets.txt
printf 'GP-GATE3-UNKNOWN\n' > build/gate3-crash/scans.txt
ulimit -c unlimited
printf 'core_pattern: '; cat /proc/sys/kernel/core_pattern
set +e
./build/debug/gated build/gate3-crash/tickets.txt < build/gate3-crash/scans.txt
status=$?
set -e
printf 'gated exit status: %s\n' "$status"
if [ "$status" -eq 0 ]; then exit 1; fi
# The host owns core_pattern in most containers. GDB can save a core even then.
if ! ls build/gate3-crash/core* >/dev/null 2>&1; then
    gdb -q -batch -ex run -ex 'generate-core-file build/gate3-crash/core.gdb' \
      --args ./build/debug/gated build/gate3-crash/tickets.txt \
      < build/gate3-crash/scans.txt
fi
ls -lh build/gate3-crash/core*
