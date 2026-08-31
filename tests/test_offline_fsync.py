#!/usr/bin/env python3
"""An offline admission syncs the log, then its directory, whether the log is new or was left
by a run that stopped before syncing the directory."""
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile

from strace_calls import calls, directory_synced


def admit(left_over):
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        ticket = root / 'tickets.txt'
        ticket.write_text('GP-000000000001\n')
        offline = root / 'offline.log'
        if left_over:
            offline.write_text('')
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
        traced = calls(trace)
        written = next((index for index, call in enumerate(traced) if call.startswith('fsync(')
                        and f'<{offline}>' in call and call.endswith('= 0')), None)
        synced = directory_synced(traced, root)
        assert written is not None and synced is not None and written < synced, (left_over, traced)


admit(left_over=False)
admit(left_over=True)
