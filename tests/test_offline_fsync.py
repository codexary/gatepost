#!/usr/bin/env python3
"""A first offline admission syncs the file and its parent directory."""
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    ticket = root / 'tickets.txt'
    ticket.write_text('GP-000000000001\n')
    offline = root / 'offline.log'
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    trace = root / 'trace.txt'
    env = dict(os.environ, GATEPOST_OFFLINE_FILE=str(offline),
               ASAN_OPTIONS="detect_leaks=0")
    run = subprocess.run(['strace', '-f', '-y', '-e', 'trace=fsync', '-o', str(trace),
                          sys.argv[1], '--hub', f'127.0.0.1:{port}', str(ticket)],
                         input=b'GP-000000000001\n', capture_output=True,
                         timeout=10, env=env)
    assert run.returncode == 0 and run.stdout == b'ACCEPT\n', (
        f'decision={run.stdout!r}; gate stderr={run.stderr!r}; returncode={run.returncode}')
    # strace -f writes a call that another traced process interrupts as two lines,
    # "fsync(3</path> <unfinished ...>" and "<... fsync resumed>) = 0"; join them again.
    started, calls = {}, []
    for line in trace.read_text().splitlines():
        pid, call = re.fullmatch(r'(?:(\d+)\s+)?(.*)', line).groups()
        if call.endswith('<unfinished ...>'):
            started[pid] = call[:-len('<unfinished ...>')]
        elif call.startswith('<... fsync resumed>'):
            calls.append(started.pop(pid, '') + call[len('<... fsync resumed>'):])
        else:
            calls.append(call)
    fsyncs = [call for call in calls if call.startswith('fsync(')]
    assert any(f'<{offline}>' in call and call.endswith('= 0') for call in fsyncs), fsyncs
    assert any(f'<{root}>' in call and call.endswith('= 0') for call in fsyncs), fsyncs
