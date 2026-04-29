#!/usr/bin/env python3
"""Every short background sync child is reaped and its list installed."""
import os
import re
import select
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path


class EventReader:
    def __init__(self, stream):
        self.fd = stream.fileno()
        self.pending = b''

    def wait_for(self, state, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            while b'\n' in self.pending:
                line, self.pending = self.pending.split(b'\n', 1)
                if state.encode() in line:
                    return line
            ready, _, _ = select.select([self.fd], [], [], deadline - time.monotonic())
            if not ready:
                break
            chunk = os.read(self.fd, 4096)
            if not chunk:
                break
            self.pending += chunk
        raise AssertionError(f"missing {state}")


with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    tickets.write_text('GP-000000000000\n', encoding='ascii')
    rounds = int(os.environ.get('GATEPOST_SYNC_ROUNDS', '32'))
    daemon = subprocess.Popen([sys.argv[1], str(tickets), str(Path(directory) / 'scans'),
                               'background'], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, text=True, bufsize=1)
    events = EventReader(daemon.stderr)
    try:
        daemon.stdin.write('GP-000000000000\n')
        daemon.stdin.flush()
        assert daemon.stdout.readline() == 'ACCEPT\n'
        for attempt in range(rounds):
            barcode = f'GP-{attempt + 1:012d}'
            tickets.write_text(barcode + '\n', encoding='ascii')
            os.kill(daemon.pid, signal.SIGHUP)
            try:
                events.wait_for('state=child_started', 3)
                complete = events.wait_for('state=background_complete', 3)
                assert re.search(rb'state=background_complete install_us=[0-9]+$', complete), complete
                daemon.stdin.write(barcode + '\n')
                daemon.stdin.flush()
                assert daemon.stdout.readline() == 'ACCEPT\n', f'round={attempt + 1} list not installed'
            except AssertionError as error:
                raise AssertionError(f'round={attempt + 1} {error}') from error
    finally:
        daemon.send_signal(signal.SIGTERM)
        daemon.communicate(timeout=10)
    assert daemon.returncode == 0, daemon.returncode
    print(f'short background syncs completed={rounds}')
