#!/usr/bin/env python3
"""Check resolver and request timeout transitions, including log deduplication."""
import select
import os
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path


def run_gate(binary, tickets, hub):
    env = dict(os.environ, GATEPOST_OFFLINE_FILE=str(tickets.parent / "first.offline"))
    gate = subprocess.Popen([binary, '--hub', hub, str(tickets)], stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=0, env=env)
    try:
        try:
            for barcode in ('GP-000000000000', 'GP-000000000001'):
                gate.stdin.write((barcode + '\n').encode())
                ready, _, _ = select.select([gate.stdout], [], [], 3)
                assert ready, (
                    "expected decision=b'ACCEPT\\n'; "
                    f'ready={ready!r}; nothing read before timeout')
                decision = os.read(gate.stdout.fileno(), 7)
                assert decision == b'ACCEPT\n', (
                    "expected decision=b'ACCEPT\\n'; "
                    f'decision={decision!r}')
        finally:
            gate.terminate()
            _, errors = gate.communicate(timeout=5)
    except AssertionError as failure:
        raise AssertionError(f'{failure}; gate stderr={errors!r}') from failure
    lines = [line for line in errors.decode().splitlines() if 'event=hub_link' in line]
    assert len(lines) == 1, (
        f'expected one event=hub_link line; count={len(lines)}; '
        f'lines={lines!r}; gate stderr={errors!r}')
    return lines[0], errors


with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    tickets.write_text('GP-000000000000\nGP-000000000001\n')
    line, errors = run_gate(sys.argv[1], tickets, 'no-hub.gatepost.invalid:43129')
    assert 'state=offline reason=resolver' in line, (
        f'expected state=offline reason=resolver; line={line!r}; gate stderr={errors!r}')
    gate = subprocess.Popen([sys.argv[1], '--hub', 'no-hub.gatepost.invalid:43129',
                             str(tickets)], stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    time.sleep(3)
    gate.terminate()
    _, errors = gate.communicate(timeout=5)
    assert errors.count(b'event=hub_resolver ') == 1, (
        f'expected one event=hub_resolver occurrence; '
        f'count={errors.count(b"event=hub_resolver ")}; gate stderr={errors!r}')
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen(2)
        listener.settimeout(3)
        # The first request consumes the 300 ms deadline; the second remains offline.
        gate = subprocess.Popen([sys.argv[1], '--hub',
                                 f'127.0.0.1:{listener.getsockname()[1]}', str(tickets)],
                                stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                stderr=subprocess.PIPE, bufsize=0,
                                env=dict(os.environ, GATEPOST_OFFLINE_FILE=str(tickets.parent / "second.offline")))
        try:
            try:
                for barcode in ('GP-000000000000', 'GP-000000000001'):
                    gate.stdin.write((barcode + '\n').encode())
                    connection, _ = listener.accept()
                    with connection:
                        connection.recv(128)
                        ready, _, _ = select.select([gate.stdout], [], [], 3)
                        assert ready, (
                            "expected decision=b'ACCEPT\\n'; "
                            f'ready={ready!r}; nothing read before timeout')
                        decision = os.read(gate.stdout.fileno(), 7)
                        assert decision == b'ACCEPT\n', (
                            "expected decision=b'ACCEPT\\n'; "
                            f'decision={decision!r}')
            finally:
                gate.terminate()
                _, errors = gate.communicate(timeout=5)
        except AssertionError as failure:
            raise AssertionError(f'{failure}; gate stderr={errors!r}') from failure
        lines = [line for line in errors.decode().splitlines() if 'event=hub_link' in line]
        assert len(lines) == 1, (
            f'expected one event=hub_link line; count={len(lines)}; '
            f'lines={lines!r}; gate stderr={errors!r}')
        assert 'state=offline reason=timeout' in lines[0], (
            f'expected state=offline reason=timeout; lines={lines!r}; gate stderr={errors!r}')
