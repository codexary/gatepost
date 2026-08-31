#!/usr/bin/env python3
"""Exercise two gate processes against one venue hub and offline fallback."""
import os
import select
import signal
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

gated, hub_binary = sys.argv[1:]
with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    tickets.write_text(''.join(f'GP-{index:012d}\n' for index in range(5)))
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        port = reserved.getsockname()[1]
    hub = subprocess.Popen([hub_binary, str(tickets), str(port), 'pool'],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert hub.stdout.readline().startswith(b'listening='), hub.stderr.read()
    gates = []
    def start_gate(**kwargs):
        command = [gated, '--gate-id', f'gate-{len(gates) + 1}',
                   '--hub', f'127.0.0.1:{port}']
        command.extend(kwargs.get('options', []))
        command.append(str(tickets))
        process = subprocess.Popen(command, stdin=subprocess.PIPE,
                                   stdout=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=0)
        gates.append(process)
        return process
    def scan(process, barcode, expected):
        process.stdin.write((barcode + '\n').encode())
        ready, _, _ = select.select([process.stdout], [], [], 3)
        assert ready, process.stderr.read()
        assert os.read(process.stdout.fileno(), len(expected) + 1) == expected.encode() + b'\n'
    try:
        first, second = start_gate(), start_gate()
        scan(first, 'GP-000000000000', 'ACCEPT')
        scan(second, 'GP-000000000000', 'REJECT')
        scan(second, 'GP-000000000001', 'ACCEPT')
        scan(first, 'bad-format', 'REJECT')
        with socket.socket() as probe:
            probe.bind(('127.0.0.1', 0))
            probe.listen(1)
            probe.settimeout(.2)
            local = subprocess.Popen([gated, '--hub',
                                      f'127.0.0.1:{probe.getsockname()[1]}', str(tickets)],
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=subprocess.PIPE)
            local.stdin.write(b'bad-format\n')
            local.stdin.close()
            assert local.stdout.readline() == b'REJECT\n'
            assert local.wait(timeout=3) == 0
            try:
                attempted, _ = probe.accept()
            except TimeoutError:
                pass
            else:
                attempted.settimeout(1)
                request = attempted.recv(128)
                attempted.close()
                assert request.startswith(b'GTP1'), request

        # The hub accepts a scan and never replies. The gate must decide offline
        # within its scan budget, even when the TCP connection succeeds.
        hanging = socket.socket()
        hanging.bind(('127.0.0.1', 0))
        hanging.listen(8)
        hanging.settimeout(3)
        slow = start_gate(options=['--hub', f'127.0.0.1:{hanging.getsockname()[1]}'])
        # The periodic link probe may arrive first; keep every connection open.
        slow.stdin.write(b'GP-000000000002\n')
        started = time.monotonic()
        connections = []
        while time.monotonic() - started < .8:
            try:
                connection, _ = hanging.accept()
                connections.append(connection)
            except TimeoutError:
                break
        ready, _, _ = select.select([slow.stdout], [], [], 1)
        assert ready and os.read(slow.stdout.fileno(), 7) == b'ACCEPT\n'
        assert time.monotonic() - started < 1.8
        for connection in connections:
            connection.close()
        hanging.close()

        unresolved = subprocess.Popen(
            [gated, '--hub', 'no-hub.gatepost.invalid:43129', str(tickets)],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            bufsize=0)
        try:
            time.sleep(.2)
            for barcode in (b'GP-000000000002', b'GP-000000000003'):
                start = time.monotonic()
                unresolved.stdin.write(barcode + b'\n')
                ready, _, _ = select.select([unresolved.stdout], [], [], .3)
                assert ready, 'unresolvable hub delayed a scan beyond 300 ms'
                assert os.read(unresolved.stdout.fileno(), 7) == b'ACCEPT\n'
                assert time.monotonic() - start < .3
        finally:
            unresolved.terminate()
            unresolved.communicate(timeout=3)

        output_listener = socket.socket()
        output_listener.bind(('127.0.0.1', 0))
        output_listener.listen(1)
        output_listener.settimeout(4)
        third = start_gate(options=['--outputs',
                           f'sim:127.0.0.1:{output_listener.getsockname()[1]}'])
        third.stdin.write(b'GP-000000000004\n')
        outputs, _ = output_listener.accept()
        outputs.settimeout(4)
        lines = b''
        while b'RELAY OPEN 2000\n' not in lines:
            lines += outputs.recv(256)
        assert b'LED NET ON\n' in lines, lines
        assert b'LIGHT GREEN\n' in lines, lines

        hub.terminate()
        hub.wait(timeout=3)
        scan(first, 'GP-000000000003', 'ACCEPT')
        scan(second, 'GP-000000000003', 'ACCEPT')
        third.stdin.write(b'GP-000000000003\n')
        lines = b''
        while b'LED NET OFF\n' not in lines:
            lines += outputs.recv(256)
        assert b'LED NET OFF\n' in lines, lines
        outputs.close()
        output_listener.close()
    finally:
        for process in gates:
            if process.poll() is None:
                process.terminate()
                process.communicate(timeout=3)
        if hub.poll() is None:
            hub.terminate()
            hub.wait(timeout=3)
