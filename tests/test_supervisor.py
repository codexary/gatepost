#!/usr/bin/env python3
"""Linux integration test for scanner restart, reload, and clean stop."""
import os
import pathlib
import select
import signal
import subprocess
import sys
import tempfile
import time

binary = pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as directory:
    tickets = pathlib.Path(directory) / 'tickets.txt'
    tickets.write_text('GP-000000000000\n', encoding='ascii')
    daemon = subprocess.Popen([binary, tickets], stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=0)
    def scan(barcode, expected):
        daemon.stdin.write((barcode + '\n').encode())
        ready, _, _ = select.select([daemon.stdout], [], [], 3)
        assert ready, 'scan timed out'
        actual = daemon.stdout.readline().decode().strip()
        assert actual == expected, (barcode, actual, expected)
    def reader_pid():
        path = pathlib.Path(f'/proc/{daemon.pid}/task/{daemon.pid}/children')
        for _ in range(100):
            children = path.read_text().split()
            if children:
                return int(children[0])
            time.sleep(.01)
        raise AssertionError('reader not started')
    try:
        scan('GP-000000000000', 'ACCEPT')
        scan('GP-000000000000', 'REJECT')
        tickets.write_text('GP-000000000000\nGP-000000000001\n', encoding='ascii')
        os.kill(daemon.pid, signal.SIGHUP)
        time.sleep(.1)
        scan('GP-000000000000', 'REJECT')
        scan('GP-000000000001', 'ACCEPT')
        old = reader_pid()
        os.kill(old, signal.SIGKILL)
        for _ in range(100):
            time.sleep(.01)
            if reader_pid() != old:
                break
        else:
            raise AssertionError('reader did not restart')
        scan('GP-000000000001', 'REJECT')
        daemon.stdin.write(b"GP-000000000002")
        os.kill(daemon.pid, signal.SIGTERM)
        daemon.stdin.close()
        assert daemon.wait(timeout=3) == 0, daemon.stderr.read()
        assert daemon.stdout.read() == b"", "partial scanner line was processed"
        print('supervisor: reload, used-state, restart, SIGTERM PASS')
    finally:
        if daemon.poll() is None:
            daemon.kill()
            daemon.wait()
