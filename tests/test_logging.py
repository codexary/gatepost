#!/usr/bin/env python3
"""Check durable cleanup after log and output failures."""
import subprocess
import sys
import tempfile
from pathlib import Path

binary = sys.argv[1]
with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    log = Path(directory) / 'scan.log'
    tickets.write_text('GP-000000000000\n')
    scan = b'GP-000000000000\n'
    result = subprocess.run([binary, str(tickets), str(log)], input=scan,
                            capture_output=True, timeout=5)
    assert result.returncode == 0, result.stderr
    assert result.stdout == b'ACCEPT\n'
    assert log.read_text() == 'barcode=GP-000000000000 result=ACCEPT\n'

    # /dev/full accepts open() but reports ENOSPC when the buffer is flushed.
    result = subprocess.run([binary, str(tickets), '/dev/full'], input=scan,
                            capture_output=True, timeout=5)
    assert result.returncode == 1, (result.returncode, result.stderr)
    assert b'operation=log_close' in result.stderr

    with open('/dev/full', 'wb') as full:
        result = subprocess.run([binary, str(tickets), str(log)], input=scan,
                                stdout=full, stderr=subprocess.PIPE, timeout=5)
    assert result.returncode == 1, (result.returncode, result.stderr)
    assert log.read_text().count('result=ACCEPT') == 2
