#!/usr/bin/env python3
"""A report syncs the report file, then its directory, whether the file is new or was left by
a run that stopped before syncing the directory."""
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile

from strace_calls import calls, directory_synced, stop_traced


def record(left_over):
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        tickets = root / 'tickets.txt'
        tickets.write_text('GP-000000000001\n')
        reports = root / 'reports.log'
        if left_over:
            reports.write_text('')
        with socket.socket() as sock:
            sock.bind(('127.0.0.1', 0))
            port = sock.getsockname()[1]
        trace = root / 'trace.txt'
        env = dict(os.environ, GATEPOST_REPORT_FILE=str(reports), ASAN_OPTIONS='detect_leaks=0')
        hub = subprocess.Popen(['strace', '-f', '-y', '-e', 'trace=fsync', '-o', str(trace),
                                sys.argv[1], str(tickets), str(port), 'pool'],
                               env=env, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        try:
            assert hub.stdout.readline().startswith(b'listening=')
            report = ('a' * 32 + ' gate1 GP-000000000001').encode()
            with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
                peer.sendall(b'GTP1' + struct.pack('!BBHII', 2, 9, 0, len(report), 1) + report)
                head = b''
                while len(head) < 16:
                    head += peer.recv(16 - len(head))
                body = peer.recv(struct.unpack('!I', head[8:12])[0])
            assert head[5] == 10 and body == b'RECORDED', (head, body)
        finally:
            stop_traced(hub)
        traced = calls(trace)
        written = next((index for index, call in enumerate(traced) if call.startswith('fsync(')
                        and f'<{reports}>' in call and call.endswith('= 0')), None)
        synced = directory_synced(traced, root)
        assert written is not None and synced is not None and written < synced, (left_over, traced)


record(left_over=False)
record(left_over=True)
