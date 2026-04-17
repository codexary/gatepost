#!/usr/bin/env python3
"""Statistics failure after admission cannot change the scan reply."""
import os
import socket
import subprocess
import sys
import tempfile
from pathlib import Path

with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    tickets.write_text('GP-000000000000\n', encoding='ascii')
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        port = reserved.getsockname()[1]
    environment = dict(os.environ, GATEPOST_TEST_METRICS_FAIL_ONCE='1')
    hub = subprocess.Popen([sys.argv[1], str(tickets), str(port), 'pool'],
                           env=environment, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE)
    try:
        assert hub.stdout.readline().startswith(b'listening=')
        with socket.create_connection(('127.0.0.1', port), timeout=3) as client:
            client.settimeout(3)
            with client.makefile('rb') as responses:
                client.sendall(b'SCAN GP-000000000000\n')
                assert responses.readline() == b'ACCEPT\n'
                client.sendall(b'SCAN GP-000000000000\n')
                assert responses.readline() == b'REJECT\n'
    finally:
        hub.terminate()
        _, stderr = hub.communicate(timeout=3)
    assert b'event=metrics_record state=failed total=1' in stderr, stderr
