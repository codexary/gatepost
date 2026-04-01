#!/usr/bin/env python3
"""End-to-end device backend checks with a PTY and loopback simulator."""
import os
import pty
import select
import signal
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
    def run(*args, data=b''):
        return subprocess.run([binary, *args, str(tickets)], input=data,
                              capture_output=True, timeout=5)
    assert run('--scanner', 'bad').returncode == 2
    assert run('--outputs', 'sim:host:0').returncode == 2
    assert run('--scanner', 'stdin', data=b'GP-000000000000\n').stdout == b'ACCEPT\n'
    assert run('--scanner', 'stdin', data=b'GP-000000000000\r\n').stdout == b'ACCEPT\n'
    too_long = b'X' * 300 + b'\nGP-000000000000\n'
    assert run(data=too_long).stdout == b'REJECT\nACCEPT\n'

    master, slave = pty.openpty()
    name = os.ttyname(slave)
    proc = subprocess.Popen([binary, '--scanner', f'tty:{name}', str(tickets)],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    os.write(master, b'GP-000000000000\r\n')
    ready, _, _ = select.select([proc.stdout], [], [], 3)
    assert ready and proc.stdout.readline() == b'ACCEPT\n'
    proc.terminate()
    proc.wait(timeout=3)
    os.close(master)
    os.close(slave)

    scan_listener = socket.socket()
    output_listener = socket.socket()
    for listener in (scan_listener, output_listener):
        listener.bind(('127.0.0.1', 0))
        listener.listen(1)
        listener.settimeout(5)
    scan_port = scan_listener.getsockname()[1]
    output_port = output_listener.getsockname()[1]
    proc = subprocess.Popen([binary, '--gate-id', 'gate-3', '--scanner',
                             f'sim:127.0.0.1:{scan_port}', '--outputs',
                             f'sim:127.0.0.1:{output_port}', str(tickets)],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        scanner, _ = scan_listener.accept()
    except TimeoutError as error:
        proc.terminate()
        _, stderr = proc.communicate(timeout=3)
        raise AssertionError(f'scanner did not connect: status={proc.returncode} stderr={stderr!r}') from error
    scanner.settimeout(5)
    hello = b''
    while not hello.endswith(b'\n'):
        hello += scanner.recv(256)
    assert hello == b'HELLO gate-3 scanner 1\n'
    scanner.sendall(b'SCAN GP-000000000000\n')
    outputs, _ = output_listener.accept()
    outputs.settimeout(5)
    collected = b''
    limit = time.monotonic() + 4
    while b'LIGHT OFF\n' not in collected and time.monotonic() < limit:
        collected += outputs.recv(256)
    assert b'HELLO gate-3 outputs 1\n' in collected, collected
    assert b'LED NET OFF\n' in collected, collected
    assert b'LIGHT GREEN\nRELAY OPEN 2000\n' in collected, collected
    assert b'LIGHT OFF\n' in collected, collected
    outputs.sendall(b'PASSED\n')
    children = Path(f'/proc/{proc.pid}/task/{proc.pid}/children').read_text().split()
    assert len(children) == 1
    os.kill(int(children[0]), signal.SIGKILL)
    scanner.close()
    scanner, _ = scan_listener.accept()
    scanner.settimeout(5)
    hello = b''
    while not hello.endswith(b'\n'):
        hello += scanner.recv(256)
    assert hello == b'HELLO gate-3 scanner 1\n'
    scanner.sendall(b'SCAN GP-000000000000\n')
    collected = b''
    limit = time.monotonic() + 3
    while b'LIGHT RED\n' not in collected and time.monotonic() < limit:
        collected += outputs.recv(256)
    assert b'LIGHT RED\n' in collected, collected
    output_listener.settimeout(.2)
    try:
        unexpected, _ = output_listener.accept()
    except TimeoutError:
        pass
    else:
        unexpected.close()
        raise AssertionError('output connection was replaced on reader restart')
    outputs.close()
    proc.terminate()
    proc.communicate(timeout=3)
    scan_listener.close()
    output_listener.close()

    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen(1)
        listener.settimeout(5)
        port = listener.getsockname()[1]
        proc = subprocess.Popen([binary, '--scanner', f'sim:127.0.0.1:{port}',
                                 str(tickets)], stdout=subprocess.PIPE,
                                stderr=subprocess.PIPE)
        scanner, _ = listener.accept()
        scanner.settimeout(5)
        assert scanner.recv(256) == b'HELLO gate-1 scanner 1\n'
        scans = ((b'SCAN GP-000000000000\r\n', b'REJECT\n'),
                 (b'SCAN GP-000000000000\x00\n', b'REJECT\n'),
                 (b'SCAN GP-000000000000\x80\n', b'REJECT\n'),
                 (b'SCAN GP-000000000000 MORE\n', b'REJECT\n'),
                 (b'SCAN GP-000000000000\tMORE\n', b'REJECT\n'),
                 (b'SCAN ' + b'X' * 250 + b'\n', b'REJECT\n'))
        for scan_line, expected in scans:
            scanner.sendall(scan_line)
            ready, _, _ = select.select([proc.stdout], [], [], 5)
            assert ready and proc.stdout.readline() == expected
        scanner.sendall(b'SCAN ' + b'X' * 251 + b'\nSCAN GP-000000000000\n')
        ready, _, _ = select.select([proc.stdout], [], [], 5)
        assert ready and proc.stdout.readline() == b'ACCEPT\n'
        ready, _, _ = select.select([proc.stdout], [], [], .2)
        assert not ready, 'overlong wire line produced a second decision'
        scanner.close()
        proc.terminate()
        _, stderr = proc.communicate(timeout=3)
        assert stderr.count(b'event=scanner_line gate=gate-1 result=invalid') == 5, stderr
        assert stderr.count(b'event=scanner_line gate=gate-1 result=overlong') == 1, stderr
