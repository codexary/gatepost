#!/usr/bin/env python3
"""A failed name lookup must alert without stopping the hub listener."""
import os
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

binary = sys.argv[1]
with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    tickets.write_text('GP-000000000000\n')
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        port = reserved.getsockname()[1]
    env = dict(os.environ, GATEPOST_DC_PROBE='1', GATEPOST_DC_HOST='invalid.invalid')
    process = subprocess.Popen([binary, str(tickets), str(port), 'pool'],
                               env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        assert process.stdout.readline().startswith(b'listening=')
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            line = process.stderr.readline()
            if b'event=dc_dns state=failed reason=never_resolved' in line:
                break
        else:
            raise AssertionError('DNS failure did not alert')
        with socket.create_connection(('127.0.0.1', port), timeout=1) as connection:
            connection.sendall(b'STATS\n')
            assert connection.recv(64).startswith(b'scans=')
    finally:
        process.terminate()
        process.communicate(timeout=3)
