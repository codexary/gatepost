#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/scan-observation
python3 tools/gen_tickets.py 1 build/scan-observation/tickets.txt
printf 'GP-000000000000\n' > build/scan-observation/one-scan.txt
uname -srm > build/scan-observation/kernel.txt
strace -f -c -o build/scan-observation/summary.txt \
    build/debug/gated build/scan-observation/tickets.txt build/scan-observation/scan.log \
    < build/scan-observation/one-scan.txt > build/scan-observation/reply.txt
strace -tt -o build/scan-observation/scan.trace \
    -e trace=read,write,openat,close,clock_gettime,rt_sigaction,rt_sigprocmask,poll,ppoll,wait4 \
    build/debug/gated build/scan-observation/tickets.txt build/scan-observation/scan.log \
    < build/scan-observation/one-scan.txt > /dev/null
cat build/scan-observation/kernel.txt build/scan-observation/reply.txt \
    build/scan-observation/summary.txt build/scan-observation/scan.trace
