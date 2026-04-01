#!/usr/bin/env python3
"""Linux integration test for scanner restart, reload, and clean stop."""
import os
import pathlib
import select
import signal
import socket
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

    idle = subprocess.Popen([binary, tickets], stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        child = None
        path = pathlib.Path(f'/proc/{idle.pid}/task/{idle.pid}/children')
        for _ in range(100):
            children = path.read_text().split()
            if children:
                child = int(children[0])
                break
            time.sleep(.01)
        assert child is not None
        time.sleep(.1)
        start = time.monotonic()
        os.kill(child, signal.SIGTERM)
        assert idle.wait(timeout=3) == 0, idle.stderr.read()
        assert time.monotonic() - start < 2.5
    finally:
        if idle.poll() is None:
            idle.kill()
            idle.wait()

    notify_path = str(pathlib.Path(directory) / 'notify.sock')
    with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as notify:
        notify.bind(notify_path)
        notify.settimeout(.25)
        environment = dict(os.environ, NOTIFY_SOCKET=notify_path,
                           GATEPOST_READER_BINARY='/nonexistent/gatepost-reader')
        missing = subprocess.run([binary, tickets], input=b'', capture_output=True,
                                 env=environment, timeout=3)
        assert missing.returncode == 1
        assert b'operation=reader_exec' in missing.stderr
        messages = []
        while True:
            try:
                messages.append(notify.recv(256))
            except TimeoutError:
                break
        assert not any(b'READY=1' in message for message in messages), messages
