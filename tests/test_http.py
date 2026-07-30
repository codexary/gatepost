#!/usr/bin/env python3
"""HTTP status and ticket distribution against the C hub and gate."""
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
from urllib import request, error

GATED, HUB = sys.argv[1:]

def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]

def raw_http(data):
    with socket.create_connection(('127.0.0.1', 8081), timeout=2) as peer:
        peer.sendall(data)
        response = bytearray()
        while block := peer.recv(4096):
            response.extend(block)
    return bytes(response)

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    source = root / 'hub.txt'
    source.write_text('GP-000000000001\nGP-000000000002\n')
    gate_file = root / 'gate.txt'
    gate_file.write_text('GP-999999999999\n')
    port = free_port()
    environment = os.environ.copy()
    environment['GATEPOST_STATUS'] = '1'
    hub = subprocess.Popen([HUB, str(source), str(port), 'pool'], env=environment,
                           stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    try:
        for _ in range(100):
            try:
                with socket.create_connection(('127.0.0.1', 8081), timeout=.1):
                    break
            except OSError:
                time.sleep(.02)
        else:
            raise AssertionError('HTTP listener did not start')
        wrong = raw_http(b'GET /status HTTP/1.1\r\nHost: wrong.example\r\n\r\n')
        assert wrong.startswith(b'HTTP/1.1 400'), wrong[:120]
        good = raw_http(b'GET /status HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
        assert good.startswith(b'HTTP/1.1 200'), good[:120]
        full = raw_http(b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
        head, body = full.split(b'\r\n\r\n', 1)
        assert body == source.read_bytes()
        etag = next(line.split(b': ', 1)[1] for line in head.split(b'\r\n') if line.startswith(b'ETag:'))
        conditional = raw_http(b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\nIf-None-Match: ' + etag + b'\r\n\r\n')
        assert conditional.startswith(b'HTTP/1.1 304'), conditional[:120]
        partial = raw_http(b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\nRange: bytes=3-\r\n\r\n')
        partial_head, partial_body = partial.split(b'\r\n\r\n', 1)
        assert partial_head.startswith(b'HTTP/1.1 206') and partial_body == body[3:]
        assert b'Content-Range: bytes 3-' in partial_head
        gate = subprocess.run([GATED, '--hub', f'127.0.0.1:{port}', str(gate_file)],
                              input='GP-000000000001\n', text=True, capture_output=True,
                              timeout=5)
        assert gate.returncode == 0 and gate.stdout == 'ACCEPT\n', gate
        assert gate_file.read_bytes() == body
        assert (root / 'gate.txt.etag').read_text().strip().encode() == etag
    finally:
        hub.terminate()
        hub.wait(timeout=3)
