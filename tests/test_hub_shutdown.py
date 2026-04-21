#!/usr/bin/env python3
"""A listen failure after pool startup must not outlive its shared state."""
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
        reserved.listen()
        port = reserved.getsockname()[1]
        result = subprocess.run([sys.argv[1], str(tickets), str(port), 'pool'],
                                capture_output=True, timeout=5, check=False)
    assert result.returncode == 1, result
    assert b'event=operation_failed operation=bind_listen' in result.stderr, result.stderr
    assert b'AddressSanitizer' not in result.stderr, result.stderr
    assert b'ThreadSanitizer' not in result.stderr, result.stderr
